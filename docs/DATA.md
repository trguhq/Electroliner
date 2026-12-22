# Data sources

| What | Source | Licence | Where it lands |
|---|---|---|---|
| Track alignment, Howard to Dempster | OpenStreetMap relation 2400823, "CTA Yellow Line: Howard → Dempster-Skokie", fetched 2026-12-14 from api.openstreetmap.org | ODbL 1.0, © OpenStreetMap contributors | `data/raw/osm_relation_2400823.osm`, `src/gen/route_howard_dempster.cpp` |
| Track alignment, Dempster to Harmswoods | The abandoned right-of-way as OpenStreetMap maps it (ways tagged railway=abandoned/disused, old operator CNS&M), read 2026-12-14 | ODbL 1.0 | `data/raw/extension_dempster_harmswoods.csv`, `src/gen/route_howard_dempster.cpp` |
| Ground heights | USGS 3D Elevation Program, 3DEPElevation ImageServer, bare earth, about 2 m cells, NAVD88 | Public domain (US Government work) | `src/gen/route_howard_dempster.cpp` (profile, ground beside the track, and a 25 m grid reaching 1.2 km either side); the raster itself (44 MB) is not committed |
| Streets, building footprints, grade crossings | OpenStreetMap ways tagged highway / building and level-crossing nodes, fetched 2026-12-14 (Overpass for the south half, api.openstreetmap.org tiles for the north) | ODbL 1.0, © OpenStreetMap contributors | `src/gen/scene_howard_dempster.cpp`, `data/howard_dempster_buildings.csv`; raw extracts (18 MB) not committed |
| Building footprints where OpenStreetMap has none (the Evanston line: north Evanston and Wilmette) | Microsoft Global ML Building Footprints, quadkey tiles 030222213 and 030222231 (github.com/microsoft/GlobalMLBuildingFootprints), read 2026-12-19 | ODbL 1.0, © Microsoft | `src/gen/scene_evanston.cpp`, `data/evanston_buildings.csv` (ids from 9,000,000,001); the tiles (148 MB) are not committed |
| Year built, property class, storeys, wall material | Cook County Assessor's Office open data (datacatalog.cookcountyil.gov): Parcel Universe `pabr-t5kh`, Single and Multi-Family Improvement Characteristics `x54s-btds`, Residential Condominium Unit Characteristics `3r7i-mrz4`, Commercial Valuation Data `csik-bsws`; tax year 2026 (not yet final) | No licence stated on the portal; attribution "Cook County Assessor's Office". Only the derived year and type per building are kept here | same two files |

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

## How the scene is made (`tools/build_scene.py`)

The scene is meant to stand for about 1950.

- **Streets** are today's, less the expressway (the Edens opened in 1951) and less
  service roads and alleys. Widths are by class, not surveyed. Streets tagged as
  bridges are drawn as level decks between their ends.
- **Grade crossings**: East Prairie, Crawford, Kostner, Oakton, Main, Niles Center.
  Searle Parkway, a crossing today, is left out: the CERA track map shows no such
  street. That map shows automatic gates with flashers at Crawford, Oakton and
  Niles Center Road and gates at Kostner and Main, but as they stood at
  abandonment in 1963, not in 1950; all six get the same flashers and gates here.
- **North of Dempster** the track is gone and today's map has no crossings to read,
  so the through streets that meet the old right-of-way on the level are taken as
  grade crossings: Dempster Street, Gross Point Road, Church Street, Golf Road.
  (Superseded: Harmswoods is now placed at Golf Road, then Simpson Street, where the timetable's
  mileage and CERA track map 1 put it.) Harmswoods (opened 6/5/26) was placed just south of Old Orchard Road, then Harrison
  Street, from CERA track map 1; its platforms, shelter and lot are guesses. The
  ground is today's, so anything regraded since 1963 is wrong. No block signals are
  placed north of Dempster yet.
- **Streets over the track** (Chicago, Custer, Ridge, Asbury) are level decks
  5.4 m above the rails, or at street level if that is higher, with the street
  ramped up to them over 45 m either side, on solid fill behind abutment walls.
  Real deck heights are not surveyed.
- **Street grades**: each street's height is the ground's, evened out along its
  length; within 60 m of the track the ground is cut down to the street.
- **Railway bridges** have plate girders, piers about every 24 m and abutments,
  all generic; the real structures have not been looked up.
- **Closed local stations** (Ridge, Asbury, Dodge, Crawford, Kostner, Oakton, Main;
  opened 3/28/25, closed 3/27/48): the track map shows high-level platforms at
  each. Drawn as disused platforms with a small station house, with stairs to the
  street bridge at Ridge and Asbury. Their exact position along the track,
  and whether they still stood in 1950, are guesses.
- **Block signals**: one for our direction where the map shows numbered pairs
  (89, 93, 95, 101, 107, 115, 121, 127, 131), as of 1963. The type (a three-light
  colour signal) is a guess. They show red behind the train and yellow one block
  further back; there are no other trains, so the road ahead is always green.
- **Traffic**: cars run both ways on the named through streets (52 km of them),
  keep their distance and stop for a working crossing. One generic late-1940s
  sedan in six colours.
- **Parking lots**: one at Dempster Street station, where the CERA map marks a lot
  (its size and place are guesses), and 37 beside larger shops, works and public
  buildings wherever a 15 m strip beside the building is clear of streets and
  other buildings. None is surveyed.
- **Water**: the North Shore Channel, from the map, as a flat strip.
- **Buildings** are today's footprints, each matched to the nearest assessor parcel
  within 32 m. A building is kept if its year built is 1952 or earlier, dropped if
  later. With no year it is kept only east of the North Shore Channel (Evanston and
  Chicago, built up long before 1950). Of 4,396 footprints within 420 m of the track,
  1,924 are kept. Each is then generated from its footprint, type, storeys and wall
  material; none is modelled individually.
- **Confidence rating**, 1 to 5, in `data/howard_dempster_buildings.csv` and shown
  in the simulator with the `B` key:
  5 modelled by hand from photographs or drawings (none yet);
  4 year known, type known from the assessor, simple footprint (1,497);
  3 year known, but type or shape is a guess (329);
  2 no year, kept because the district was built up (59);
  1 no year and no type (39).
- What this cannot see: anything standing in 1950 and demolished since, and any
  building whose "year built" is really a later rebuilding.
- **Trees** are placed by rule, not surveyed: a row along each side of residential
  streets where there is a kept building within 42 m, and one in about half the
  yards. 3,724 in all.
- **Power**: third rail from Howard to 4,400 m (about East Prairie Road) and
  overhead wire beyond, with the train's poles down or up to match. The change
  point is as the CERA track map marks it (third rail to about East Prairie Road); the wire's supports are
  plain steel bridges every 45 m, not the real structures. A pole line with two
  crossarms runs along the left of the right of way.
- **Stations** are guesses: high platforms and canopies at Howard Street, low
  platforms, a shelter and a plain hipped-roof building at Dempster Street.

## Known limits

- The alignment is today's Yellow Line. Where the CTA has moved track since 1950
  (Howard yard throat, the Skokie Shops area) this is not the 1950 line.
- Only one track is surveyed. The second is drawn 3.96 m to the left, an assumption.
- The steepest grade, 3.9% leaving Howard, is where the line drops from the
  embankment into the cut; it has not been checked against a profile drawing.
- No superelevation.
- OpenStreetMap tags one underpass and four bridges on this stretch. Roads crossing
  over the cut are not modelled.

## Light, seasons and the start screen's maps

- Sun: declination from the day of the year and the equation of time, for 42.03 N 87.72 W
  on Central time; good to about a degree. Daylight time: last Sunday of April to last
  Sunday of September, to the last Sunday of October from 1955, and War Time all year from
  9 February 1942 to 30 September 1945 (as the tz database has it for America/Chicago).
- ASSUMED: when lamps are lit through the night (`lamps_at` in `src/sim.cpp`), the dates
  the seasons turn (`season_of` in `src/world.cpp`), where streetlights and yard lights
  stand, and every lamp fitting.
- Sky: the sun by the Astronomical Almanac's low-precision formula; the moon by its
  low-precision series, shifted for the observer's place on the Earth, with its phase
  from the angle between moon and sun (checked against the solar eclipse of 12 September
  and the lunar eclipse of 26 September 1950); Mercury to Saturn from E. M. Standish's
  mean orbital elements (JPL), checked against the oppositions of 1950. Stars: the 1000
  brightest that rise over Chicago, from the Yale Bright Star Catalogue, 5th edition
  (public domain), precessed to 1950, with magnitude and B-V colour
  (`tools/build_stars.py`). Sun, moon, stars and planets are drawn larger than life so
  that they show; no twinkling, no Milky Way, and the weather is always clear.
- `web/map_route.png`: drawn by `tools/build_maps.py` from the same OpenStreetMap streets
  and building footprints as the scene (ODbL, (c) OpenStreetMap contributors).
- `web/map_line.png`: SCHEMATIC. The lake shore and all stations outside the stretch built
  are placed from approximate coordinates, good to a kilometre or so; not from a survey.

## Bridge abutments

Shapes follow period practice, not surveys of these bridges: I. O. Baker, *A Treatise on
Masonry Construction* (ch. XV: wing abutments flared about 30 degrees, wing tops falling
with the 1.5:1 bank and stopping about a metre high); Illinois Central concrete
specifications as quoted in period texts (vertical or 1:12 faces, sloped monolithic wing
tops, copings). Bridge inventories (johnmarvigbridges.org) record that Hartrey Avenue and
both ends of the North Shore Channel viaduct in fact had open concrete "skeleton"
abutments, and Dodge Avenue had steel-bent approach spans; these are NOT yet modelled.

## Wilson Avenue to Howard Street (the 'L')

- Track: the four tracks of the North Side main line from OpenStreetMap (ODbL): route
  relations 122552, 124354, 2584584 and 2400824 give tracks 4, 3, 2 and 1. The North Shore
  Line used the outer pair, so ours is track 4 northbound and track 1 southbound (the track
  assignment is inferred from chicago-l.org's accounts, not stated there for 1950).
  This is TODAY'S geometry: Wilson was rebuilt in 2014-17 and Lawrence to Bryn Mawr in
  2021-25, so track spacing and platform places there are not those of 1950.
- The 1950 embankment: today's map shows one viaduct from Wilson to north of Bryn Mawr,
  and the elevation data shows the ground under it. The model keeps the steel structure
  as far as 60 m north of Lawrence Avenue, restores solid fill from there at the level
  the line has at either end, and bridges each street that crosses (`tools/build_route.py`).
- ASSUMED: concrete retaining walls both sides wherever the fill stands 2 m above the
  ground beside it; the form of every station (island platforms where today's tracks
  stand apart, canopy, stair enclosure, lamps); no station houses at street level yet.
- Through Howard the model joins track 4 to the Skokie Valley line with a smooth curve
  and swings the southbound line across to track 1. That is a guess at the route, not
  the 1950 track layout; the yard, the loop of 1950 and the Evanston line are not modelled.
- Stations and their history, track numbering, and where North Shore trains called:
  chicago-l.org station and operations pages (reference only, nothing copied).
- Buildings: as elsewhere, OpenStreetMap footprints kept only where Cook County Assessor
  records date them to 1952 or earlier (or give no date in a district built up by 1950).
  Elevation: a second USGS 3DEP raster for the area.

## The train's interior, lamps, and the lineside of the Skokie Valley line

- Interior: the layout is read from the plan in the CERA fold-out (Section A-1 coach and
  smoker, C coach, B tavern-lounge, A coach and smoker) to about 0.2 m; fittings and
  colours follow photographs of the preserved 801-802 at the Illinois Railway Museum
  supplied by the project owner (reference only, not in the repository). ASSUMED: the
  tavern-lounge's upholstery colour, which side of the train the plan's upper half is,
  all heights and the sizes of fittings. The circus murals of the lounge, the toilets'
  fittings, the steps in the vestibules and the left front seat beside the cab are not
  modelled. The side windows are real openings, so the interior shows from outside too;
  the windscreen and the cab's own windows are painted. The cab is a closed compartment
  on the right half of the front, with the foremost passenger seat beside it (as the plan
  shows); only the leading end's cab is modelled inside.
- Headlight and tail markers as the project owner describes them: one headlight in the
  forehead, the two small lamps beside it red markers lit at the trailing end.
- After two period colour photographs supplied by the project owner: wooden poles with
  crossarms either side of the track carrying the trolley wire on span wires, signals as
  round black targets on a mast, pale gravel ballast, tall grass to the ballast's edge,
  and a line of steel transmission towers beside the track. The towers stand where
  OpenStreetMap (ODbL) maps today's 138 kV line along the right of way, from about the
  North Shore Channel northward; that each of them stood in 1950 is ASSUMED, and their
  form and height are generic.

## The skyline of the Loop

`data/skyline.json`: the twenty tallest buildings standing in Chicago at the end of 1950,
each as a stack of tiers, compiled for this project from Wikipedia's lists and building
articles, CTBUH figures as quoted there, National Register nominations and similar pages
(`docs/skyline_report.txt` gives the ranking, the sources' disagreements and what is
uncertain). Heights, storeys and materials are mostly sourced; most plan sizes of tiers
and setback levels are ESTIMATES, and each building carries a confidence from 1 to 5.
Least certain: the Morrison Hotel tower and 33 North LaSalle (confidence 1). The Palmolive
Building is modelled with its masonry to 142.6 m and the beacon mast above. Night lighting
about 1950 is not established except for the Palmolive beacon. Positions are good to
10-20 m. They are drawn in a far layer through thin haze, so they show from the 'L'.

## Belmont Avenue to Wilson Avenue

As Wilson to Howard: today's four tracks from OpenStreetMap, the outer pair ours, with
its own elevation raster and assessor extract (`build/south2/`, not committed). All of it
is steel elevated structure, as it was in 1950, and so is the stretch on to 60 m north of
Lawrence Avenue: one long bridge in the route data, drawn with a bent of steel columns
and a cross girder every 50 ft, deck girders below the rails, and the street or alley at
ground level beneath. The bents' places, the number of columns and every detail of the
steelwork are generic. The curves at Sheridan Road are as sharp as the map draws them
(about 48 m radius); the train has no speed restrictions of its own yet. Belmont and
Wilson are stops; Addison and Sheridan Road are passed. The Ravenswood line's junction
north of Belmont is not modelled.

Buildings are now taken out to 840 m from the track in the suburbs and 520 m in the city
(twice the earlier reach): about 13,600 in all.

## Chicago Avenue to Belmont Avenue (the 'L' North Side main line, continued)

Raw downloads in `build/south3/` (not committed): OpenStreetMap extract for 41.8885-41.934 N,
87.672-87.622 W (ODbL), Cook County Assessor records for Lake View and North Chicago
townships, and a USGS 3DEP raster for the same box. Track from the same route relations as
further north. Stations are today's (Chicago, Sedgwick, Armitage, Fullerton, Diversey,
Wellington); the stations of 1950 that have since gone (Willow among them) are not modelled.
South of the subway portal north of Armitage today's map has two tracks where the structure
of 1950 carried four.

## Other tracks (`tools/build_branches.py`, `src/gen/branches.cpp`)

Every other track in the extracts within 1.5 km of the route and not in tunnel: 'L' branches
(Ravenswood, Evanston, the subway incline), yards and the Skokie Shops, the steam railroads
(the Chicago & North Western), and lines the map marks abandoned, razed or disused. About
115 km of track. These are today's tracks and the map's record of abandoned ones: that each
was there in 1950, and that nothing of 1950 is missing, is ASSUMED. Their heights come from
the elevation data (the 'L' structure 6.4 m over the street, as on the route). The outer pair
of tracks from Chicago Avenue to the subway portal is drawn 3.9 m either side of today's
pair: ASSUMED positions. The Electroliner runs only on its own route.

## Roosevelt Road to Chicago Avenue (the Loop)

Raw downloads in `build/south4/` (not committed): OpenStreetMap extract for 41.860-41.896 N,
87.650-87.610 W (ODbL), Cook County Assessor records, USGS 3DEP raster. The northbound way
is found through today's track map: the east track from Roosevelt Road, up Wabash Avenue,
west along Lake Street, and north over the river past the Merchandise Mart. Stations are
placed from the 1949 timetable's list: Madison and Wabash and Randolph and Wabash (replaced
in 2017 by one station between them) and Grand Avenue (closed 1970) at their streets; their
platforms are generic. The southbound half of the Loop (Wells and Van Buren Streets) is drawn
as track but trains cannot yet run on it.

## The southbound line round the Loop

Found through the track map like the northbound one: from the Merchandise Mart down Wells
Street, east along Van Buren Street and south to Roosevelt Road, with the five stations of
the 1949 timetable placed at their streets. A southbound train follows this line between
the two junctions (1,699 m against 1,680 m of the northbound side: distances along it are
scaled by 1 %). Both Loop tracks ran counter-clockwise in 1950.

## Landmark buildings (`data/skyline.json`, `data/demolished.json`)

Each has a model of its own, built from stacked tiers: a plain one for the distant skyline
and, within 4.5 km, a closer one with a window to every storey, a street front and cornices.
`data/demolished.json` adds 31 large buildings that stood in June 1950 and are gone (Grand
Central Station, the Federal Building, LaSalle Street Station, the Stock Exchange, the
Edgewater Beach Hotel and others), from web research: positions from street corners
(about +-10 m), sizes from cited figures where found and otherwise estimated; each entry
carries a confidence rating and its sources. No generic building is generated where one stands.

## Cemeteries and parks

Today's map gives their outlines and their drives and walks; no generic buildings are placed
inside them. Trees are scattered through them. In the cemeteries, headstones in rows with
occasional obelisks, pillars and small mausoleums, and a brick wall round the grounds: all
generic, placed by rule, within 380 m of the track. Lake Willowmere in Graceland Cemetery is
an oval at an ASSUMED place and size. That each park existed in 1950 is ASSUMED (Millennium
Park and Maggie Daley Park, railroad yards then, are left out). Across large open land the
buildings beyond are taken out to 1.5 km.

## Other trains (`src/cta.cpp`)

On scheduled runs the CTA's North-South trains run on the middle pair of tracks between the
subway incline north of Armitage and Howard Street: 4000-series cars modelled from the
CTA's car sheet of 23 May 1951, in the brown and orange of 1950. Stations and the A/B
skip-stop pattern are from the CTA employees' guide of July 1949. Intervals and train
lengths are ASSUMED (rush 3 min and 8 cars, midday 5 and 6, evening 8 and 4, night 20 and 2).

## Schoolyards and playing fields; the power line; switches

School grounds on today's map that hold a building of 1950 or before are cinder and asphalt
yards (35); pitches on or beside them are mown grass (22) and running tracks cinder ovals.
That grounds and fields had today's extent in 1950 is ASSUMED. The 138 kV line is followed
on away from the track out to 1.8 km so that it does not end in mid-air. The map's
crossovers between running tracks are drawn, so switches show where tracks join.

The steel 'L' structure stands 14 ft clear of the street (an 1897 description of the Union
Loop, on chicagology.com, gives that figure), which puts the rails about 21 ft (6.4 m) up.
Its form follows colour photographs supplied by the project owner: brown-painted steel,
curved knee braces, plank walks and timber railings outside the outer tracks. Street lamps
likewise: twin pendant lanterns on a post downtown, a curved arm on a taller pole elsewhere.

## Dempster Street to the Illinois-Wisconsin line (Skokie Valley Route and Milwaukee Division)

- **Alignment:** `data/raw/extension_harmswoods_stateline.csv`: the centre line of today's
  OpenStreetMap (ODbL) abandoned-railway and path ways along the old right-of-way (see
  `docs/north_research.md` for the ways), decimated. `tools/build_route.py` drops points less
  than 15 m off the chord and rounds the remaining corners (Gaussian of 80 m), because the
  paths jog at road crossings where the railway ran straight. The curve at Lake Bluff and the
  reverse curve at North Chicago Junction are as the map's ways give them, smoothed: ASSUMED
  in detail.
- **Straights (whole line):** map nodes less than 1.2 m ('L') or 2.5 m (Skokie Valley) off the
  chord between the nodes kept either side are moved onto it, so tangent track has no S-bends.
- **Heights:** USGS 3D Elevation Program rasters in eleven bands (`build/north2/dem_n*.tif`,
  not committed), with longer vertical curves north of Old Orchard Road (sigma 150 m), since
  today's ground there includes ramps and an expressway on the roadbed.
- **Ground grid:** stored row by row, only the columns within 1.2 km west and 3 km east of
  the line.
- **Streets, footprints, parks, cemeteries, water, school grounds, power lines:** OpenStreetMap
  (ODbL), a strip three map tiles wide fetched through the OSM API, 2026-12-14.
- **Years built:** Cook County Assessor as before (Niles, New Trier and Northfield
  townships); Lake County, Illinois GIS tax-parcel layer (`improve_year_built`: houses
  only; attribution to Lake County, Illinois GIS; terms not verified). A building with no
  year is kept, rated 1 or 2, if at least 60% of the dated lots within 180 m were built on by
  1952 and it is under 1,500 m2.
- **Side streets later than 1950:** outside the city a residential street piece with no
  kept building within 75 m of at least 15% of its length is left out, unless it runs
  straight for 450 m or more.
- **Stations:** places and names from the timetable of 5 June 1949 and
  `docs/north_research.md`. The buildings are one generic stucco-and-tile model; North
  Chicago Junction, Edison Court and Zion are generic stops. ASSUMED forms.
- **Signals:** three-light colour-light heads on aluminium masts (Railway Signaling, June
  1938: 55 signals Howard to North Chicago); one every 1,200 m north of Main Street was
  ASSUMED (superseded: each signal now stands where CERA Bulletin 107's maps put it, see the
  section on those maps at the end). On the 'L': spacing boards only (no block signals in 1950), one every 180 m ASSUMED.
- **Other tracks:** as elsewhere from OpenStreetMap, compared by eye with CERA Bulletin 107
  track maps 1 and 2 (scans at trainweb.us, reference only, not committed). Left out: the
  map's copy of our own roadbed; the North Shore & Western (removed by 1936); pieces under
  200 m that touch nothing; groups under 800 m that neither meet the route nor each other.
  Put back: the C&NW's track beside ours from Dempster Street to the county line, 16 m to
  the left: ASSUMED distance. The sidings and team tracks the CERA maps name are NOT yet drawn.
- **Landmarks:** `data/prominent_north.json`, 17 buildings; most sizes are estimates (see
  each entry's notes).
- **North Shore steel cars** (`src/nsl.cpp`): overall dimensions from the CERA bulletin's
  table for car 420; window layouts NOT measured. Service pattern ASSUMED hourly from the
  minutes of trains 401 and 701.
- **North Shore Channel viaduct:** deck truss of 130 ft on concrete piers and bents
  elsewhere, after johnmarvigbridges.org; truss depth and panels ASSUMED.
- `tools/build_scene.py` and `tools/build_branches.py` now need scipy.

## Water bodies; bridge positions

Rivers, harbours, lagoons and lakes are drawn as flat surfaces filling their mapped outlines
(today's OpenStreetMap `natural=water` outlines, including multipolygon relations such as the
Chicago River): 243 bodies. Each stands at the lowest ground height found inside its outline,
and the ground under it is lowered so banks show. A waterway mapped only as a centre line (parts
of the North Shore Channel) gets a 28 m wide outline. Outlines are today's; no 1950 shoreline
source was used.

Bridge spans are placed by projecting the map's bridge nodes onto the finished centre line.
(An earlier even stretch over the whole line put spans up to 17 m from their streets, so
streets between Loyola and Howard ran into the abutments.)

## State line to Milwaukee (Wisconsin)

**The line.** `data/raw/extension_stateline_milwaukee.csv`: the centre of the double track from
Russell Road to the bumpers at 6th and Michigan, 62.3 km. From OpenStreetMap abandoned-railway,
trail and street ways where they remain; read off the 1958 USGS 1:24,000 sheets where nothing
remains (Kenosha 42.555-42.606, Racine 42.712-42.728, the 6th Street viaduct of 1908, which was
replaced on another line in 2002); and from the 1951 Milwaukee County air photograph for the
one-block diagonal at Scott Street and the terminal lead. About 5 m uncertain where a way or the
photograph was used, 10-15 m in the map-read parts. Curves on the open line are fitted as single
arcs as south of the state line; the city line (north of Harrison Avenue, in South 5th and 6th
Streets) keeps its mapped points.

**Heights** are today's ground (USGS 3DEP), so: the "6th Street cut" (Bolivar to Howard Avenue,
filled in 1988) is not there, the line runs at today's street level through it; the embankment
from Holt Avenue to the Kinnickinnic River is as much of it as survives; the viaduct is drawn as
a steel structure over the Menomonee valley at an even grade, without the street deck it shared.
In the streets the rail head is at street level and the vertical curves are smoothed (sigma
80 m), which takes out the dips today's streets make under the freeways.

**Bridges.** A railway bridge over a street or another railway is built only where today's map
tags one or the ground still drops 2 m or more under the line. Named in the sources but failing
that test, so drawn on the level: the Pike River bridge, "South Milwaukee Road" (Forest Hill
Avenue) and the bridge over the Milwaukee Road at Holt Avenue. Where a bridge has less than
5.0 m from street to rail (Salem Boulevard, Zion: a probable bridge, from one photo caption and
the ramps the trail makes down to the street today) the street is dipped under it, not the track
raised. College Avenue is carried over the line (its bridge is gone). Washington Road, Kenosha,
is bridged: the old bank stands 3 m over the road there with a gap for it, although one reading
of the 1958 map gave a crossing symbol (uncertain).
Not modelled: the half mile of single track near Oklahoma Avenue; the road bridges at Rawson,
Howell and Norwich Avenues (level crossings here); the Belt Line bridge over the cut.

**Stations.** Kenosha, Racine, Harrison Street, Mitchell Street, Greenfield Avenue, National
Avenue and the terminal are the stops the timetable of 5 June 1949 shows; every train called at
all seven. The local platforms between are placed from the company's 1919 photograph captions
and the mileage list; which were still served in 1950 is not known. The street stops have
nothing built. The terminal has two of its four or five stub tracks.

**Signals.** Automatic blocks to Kenosha and from Ryan Road to Harrison Avenue (one signal
every 1,200 m, ASSUMED places); a home signal at each of the three towers of the manual-block
stretch between (Kenosha, Racine, Ryan); none in the streets.

**Which buildings stood in 1950.** Today's OpenStreetMap footprints, kept or dropped on this
evidence (counts are footprints within reach of the line):

| Stretch | Year on record, 1950 or earlier: kept | On the 1951 air photo: kept | No year: kept, flagged | Dropped |
|---|---|---|---|---|
| Kenosha County (state line to County Line Road) | 11,861 | - | 1,872 | 11,144 |
| Racine County | 11,243 | - | 1,064 | 5,939 |
| Oak Creek to College Avenue | - | 63 | 334 | 3,246 |
| City of Milwaukee | 15,200 | 99 | 3,004 | 3,348 |

- *Year on record*: Kenosha County's building table (joined to its parcels), the City of
  Racine's parcels (`RESYRBLT`; many pre-1900 buildings carry the placeholder 1900), and the
  City of Milwaukee's MPROP (`YR_BUILT`).
- *1951 air photo* (Milwaukee County Land Information Office, `aerial_1951`, 0.5 m a pixel):
  where no year exists, a small classifier judges whether the footprint's site was built on.
  It was trained on 8,613 Milwaukee footprints whose year is known and, on footprints held
  back, found 86 % of the old buildings and rejected 74 % of the new ones (83 % overall). It
  mostly reads how built-up the surroundings look, so treat its yes as "this block was
  developed by 1951". A footprint it accepts strongly is kept as of 1951; one it is unsure of
  is kept flagged; the rest are dropped.
- *No year, kept and flagged* (year 0 in `data/howard_dempster_buildings.csv`; the `U` key
  hides them): today's footprint with nothing of its own to date it, kept because the regional
  planning commission's "historic urban growth" outline has its district urban by 1950, or, in
  country never classed urban, taken as a farmstead. Mount Pleasant, Caledonia and the
  countryside generally have no better source that a script can read: the 1958 USGS sheets
  show every rural building, and the 1937 and 1956 air photographs exist, but neither is
  georeferenced closely enough to test a footprint automatically (not done).
- A footprint inside an outline that became urban only after 1950 is dropped.

**The map projection** is the flat one used from the start, centred near Howard Street. At
Milwaukee it stretches east-west distances by 1.6 % (0.8 % at Racine); distances along the
line, which runs north, are not affected.

**Landmarks** (`data/prominent_wis.json`, 35 buildings): heights are sourced for eleven and
estimated for the rest; setbacks, colours and all small buildings are estimates. Several have
been demolished since (the terminal, the Everett Street depot, the Pabst Building, the Nash
plant, the gas holders, the Harrison Street shops), but no separate search for demolished
buildings was made for Wisconsin as it was for Chicago.

## Earthworks later than 1950

Today's elevation data carries the fills, cuts and ramps of roads that were not there in 1950.
`tools/build_route.py` takes them out: along every freeway (`highway=motorway` and its links)
and every road named in `FLATTEN_NAMES` (the same roads the scene leaves out), for 30-45 m
either side, the ground is replaced by a straight run between the ground just beyond its two
sides. That removes what certainly was not there; it does not restore what was (a street, a
row of houses). The relocated Ryan Road (WI 100) and its overpass at Oak Creek are removed
this way; the Ryan Road of 1950, today's East Ryan Road, crosses on the level beside the
Chicago & North Western crossing.

The Wisconsin line is held to within 2.5 m of the mapped centre of the old roadbed and set
half the track spacing east of it (ours is the northbound track): the old bank shows in the
elevation data, and a line fitted more loosely ran down its side.

## The South Side 'L' behind Roosevelt Road; other trains to the timetable

The track now begins just north of 51st Street and runs 7.7 km up the South Side 'L' to
Roosevelt Road before the Loop, with streets and buildings at the usual reach (Cook County
Assessor years as elsewhere in the city), so that the view south from Roosevelt Road is not
empty. No station south of Roosevelt Road is modelled, and no service runs there. Distances
that were once measured from the start of the line are measured from `ROUTE_SOUTH0`.

Other North Shore trains (scheduled runs only) follow the public timetable of 5 June 1949,
transcribed in full to `data/timetable_1949.json` (148 trains; `web/timetable.json` is the same
file) and turned into `src/gen/timetable.cpp` by `tools/build_timetable.py`: 193 runs over the
line as built, among them the other Electroliners, the Mundelein trains as far as Deerpath and
the Shore Line trains between Roosevelt Road and Howard Street. A train's place follows from
the clock alone (it leaves each stop at its printed time); it takes no notice of the player's
train or of signals. Train lengths are assumed. Three trains have two printed times a minute or
more apart in different tables of the folder (listed under `doubtful` in the file); seven Shore
Line trains have no printed times north of North Chicago Junction and stop there.

A street the line stands 2.5 m or more above is bridged, not ramped up to a level crossing
(24th Street, North Chicago, where the old bank has been dug away for 200 m).

## The Wisconsin line set by the old bank; stations beside their streets; CTA markings

- The map's line through Wisconsin proved 2-7 m out in places. The builder now finds the middle
  of the old bank's (or cutting's) flat top in the elevation data every 50 m and puts the two
  tracks either side of it, once on the mapped points and again after the curves are fitted.
  Checked afterwards: the bank's middle lies about 2 m west of our (east) track, as it should,
  to within a metre or so over most of the line; where no bank shows (about two thirds of the
  places) the line is carried across from where one does.
- A station's platforms begin just beyond its street, on the far side for a northbound train
  (26 had been centred on the street crossing). Which side each station really stood is known
  for few of them: ASSUMED.
- Through Howard Street the map's own tracks lying within the width of ours are left out (our
  line there is a drawn connection, and they lay across it).
- The CTA's 4000-series cars carry a car number, a red disc with the letters CTA on each side
  and, on the newer cars, RAPID TRANSIT on the letterboard. The sources (chicago-l.org) give
  the brown and orange paint, "RAPID TRANSIT on the letter board" of some cars and "their early
  red disc herald" on the sides; the placing, sizes, colours and what the disc carried are
  ASSUMED.

## Milwaukee: the ground cleared for the freeways

The North–South Freeway (I-43/94) and the Marquette interchange were cut through the south side
and the edge of downtown from the late 1950s. Today's map has no streets or buildings there, so
the scene had a bare strip beside the line from Harrison Avenue to the terminal.
`tools/build_freeway_blocks.py` fills it from the 1951 county air photograph (build/wis/air1951,
not committed) and writes `data/reconstructed_mke.json`, which `tools/build_scene.py` reads:

- **Cleared ground:** within 45 m of a freeway carriageway's centre line or 26 m of a ramp's,
  and the ground enclosed by an interchange's loops.
- **Streets:** a street broken by the cleared ground is joined across it where its two ends line
  up (8 streets, 1.8 km).
- **Lots:** typical lots of the district are set along the streets across the cleared ground:
  30-foot house lots with a cottage on the alley on three lots in five, store fronts on the
  main streets, business blocks north of the Menomonee valley. Lots front the streets that the
  district's standing houses face; on the cross streets only the corner lots are used.
- **Kept or left empty:** a lot is built on only where the 1951 photograph is as busy as it is
  over nearly every house standing today (the spread of brightness over 25 m, above the
  district's 12th percentile). Open ground, yards and rail yards stay empty.
- **Status:** these are stand-ins, not the buildings that stood. In
  `data/howard_dempster_buildings.csv` they have negative ids, confidence 1 and the status
  "stand-in: ground cleared for a freeway, built up on the 1951 air photograph". With the
  first build: 697 buildings, 163 of them stores.

## Grant Park about 1950

Today's map draws Grant Park as one large multipolygon (OpenStreetMap relation 19511979), which
the downloaded extracts did not carry, so the park was bare ground. `data/grant_park_1950.json`
holds that outline, downloaded once and cut at Monroe Street: north of Monroe the ground was the
Illinois Central's open Randolph Street yard until Daley Bicentennial Plaza (1976), Millennium
Park (2004) and Maggie Daley Park (2015) were built over it. The scene draws the outline as
park; Millennium Park and Maggie Daley Park are not drawn; the Illinois Central tracks that run in
tunnel under them today are drawn in the open (`tools/build_branches.py`, OPEN_1950); buildings
of today's map with no year inside the park are dropped. The park's buildings of 1950 (the Art
Institute and the rest) are to be modelled by hand.

### The 1938 air photograph, the lawns and the 1950 lake edge

`data/grantpark.json` (researched from frame BWQ-8-50 of the Cook County flight of 29 November
1938, Illinois State Geological Survey, georeferenced to ten street corners and landmarks to
about 6.5 m; carried forward to June 1950 by the dated changes in the Grant Park National
Register nomination of 1992) holds two things:

- **buildings**, in the same form as the other landmark files: the Art Institute (the 1893
  building with Gunsaulus Hall over the tracks; McKinlock Court and the Goodman Theatre east of
  them), Buckingham Fountain, the Field Museum, Soldier Field, the Shedd Aquarium, the Adler
  Planetarium, the Chicago Public Library, the Peristyle (razed 1953), the 1931 band shell, the
  Congress Street pylons, and seventeen Michigan Avenue buildings over twelve storeys (generic
  buildings stop at twelve). Heights of the museums are estimated; the fountain's display jet is
  cut to the spray about its upper basin, as the scene has no spray to draw.
- **grounds**: lawns and elm groves (drawn as park), the rail cut and yard and the plazas (left
  as plain ground), and the 1950 lake east of the shore and Burnham Harbor (drawn as water;
  today's roads on land made since are left out). North of Monroe the 1950 shore lay 50-150 m
  west of today's.

`tools/build_grant_park.py` adds, from the same frame read by eye, the wedge of surface parking
north of Monroe (in use 1921-1976) as rows of standing cars, and leaves out today's streets on the
old yard (Columbus Drive north of Monroe, Field Boulevard, Harbor Drive and the like).

## Milwaukee's skyline and the buildings lost since 1950

- `data/skyline_mke.json`: fifteen tall buildings of central Milwaukee about 1950 beyond those
  in `data/prominent_wis.json`, among them the Chicago & North Western lakefront depot tower
  (razed 1968), Cudahy Tower, the Wells Building, the great church towers and the Majestic.
  Heights from the National Register, the 1910 Sanborn map and published figures where found,
  otherwise from storeys at about 3.8 m (each tier's note says which).
- `data/demolished_wis.json`: nine demolished buildings within 900 m of the line (eight in
  Milwaukee, Knapp School in Racine). Every height is estimated from storeys.

## The 1951 Milwaukee air photograph: tile registration

The photograph's tiles in build/wis/air1951 were asked of the county's image service for 0.006
degrees of latitude by 0.008 of longitude at 1310 x 1334 pixels. The service keeps its pixels
square in degrees, so each tile really spans 0.00815 degrees of latitude about the centre asked
for (its reply's extent says so). Everything read from the tiles before December 2026 was placed
too far from each tile's middle, up to about 120 m at the edges. `tools/photo1951.py` (the
classifier, moved here from a scratch script) and `tools/build_freeway_blocks.py` now read each
point from the tile whose centre is nearest, at the true span. The classifier's five-fold check
rose from 82.6% to 86.5% (buildings of 1950 found 89.0%, later ones rejected 80.5%); the stand-ins
on the freeway ground came to 668.

## South of Roosevelt Road: the blocks rebuilt since 1950

Between Roosevelt Road and about 25th Street most of today's buildings went up after 1950 (Dearborn
Park, Central Station, the Prairie District): in the first kilometre south of Roosevelt the scene kept
98 of 824 footprints. `tools/build_south_side_blocks.py` fills the blocks beside the 'L' from frame
BWQ-8-50 of the 1938 Cook County flight (build/chi/, not committed):

- the frame is placed on the map by a projective fit to sixteen street corners and landmarks
  (`data/georef/ilhap_1938_bwq08050.json`, errors 2-18 m);
- lots are set along today's streets where no building of 1950 stands: stores of three or four
  storeys on the main streets, flats of three storeys (some with a cottage on the alley) on the
  side streets, the lots fronting the north-south streets as Chicago's mostly do;
- a lot is built on only where the photograph is as busy and as dark as about nearly every
  standing building of 1950 nearby, and never in the rail yards traced on the frame by eye
  (west of State and east of Indiana from Roosevelt to 16th Street, and at the frame's west edge);
- 972 stand-ins with the first build, in `data/reconstructed_chi_south.json`, flagged in the
  building list like the Milwaukee ones.

Further south the tool reads frame BWQ-8-55 (18th to about 43rd Street; fitted to fourteen street
corners, errors under 6 m: `data/georef/ilhap_1938_bwq08055.json`) and fills the blocks down to about
39th Street; where both frames cover a lot, frame 55 is read. Each frame's thresholds are set from the
standing buildings it covers. With both frames: 2,710 stand-ins, 839 of them stores.

## The rail yards west of State Street about Roosevelt Road

On the 1938 frame everything west of State from Polk Street to 16th Street is railroad: Dearborn
Station's approach tracks and coach yards between Clark and State, freight houses and tracks west
of Clark to the river, and the curves of the lines along the river south of Roosevelt Road.
Dearborn Park and River City were built over them after 1950. `tools/build_yards_1950.py` writes
their outlines, traced on the frame, to `data/yards_1950.json`:

- the scene draws them on cinders and leaves out today's streets on them (but for Roosevelt, Clark,
  State and Polk) and every building there without a year of 1950 or before;
- `tools/build_branches.py` lays the Dearborn Station yards and the tracks west of Clark as a
  diagonal ladder with a stub off each of its points (track count and spacing ESTIMATED);
- six long freight houses seen on the frame are drawn as one-storey buildings;
- the South Side stand-ins (`tools/build_south_side_blocks.py`) now run north to Congress Street,
  clear of these yards and of Grant Park.

Trees: none are set on the 1950 yards (here and the Illinois Central's cut and yard in Grant Park)
nor within 5 m of any other track, where today's parks (Dearborn Park's among them) would put them.
Grant Park's lawns and fields were open ground on the 1938 photograph: its outline and lawns get a
light scatter (one tree to 4,000 m², against 700 in other parks), and its trees come mostly from the
traced elm groves and rows.

### Milwaukee's ground, the freeway corridor and the Menomonee yards (December 2026)

- The ground between buildings is drawn as city paving in Milwaukee (from about 3 km short of the
  street running to the end) and about the stations of Kenosha and Racine, not as open country.
- The freeway corridor's stand-ins are set where the 1951 photograph is as busy as all but the
  quietest 4% of the district's standing houses (it was 12%, which left lots beside the wide
  streets empty). Overlays on correctly proportioned windows of the photograph show the corridor's
  blocks filled. The business blocks north of the valley are warehouse-sized (22 by 30-42 m,
  three to five storeys).
- `tools/build_yards_1950.py` also traces, on a window of the 1951 photograph, the Milwaukee Road's
  yards along the north bank of the Menomonee either side of the Sixth Street viaduct and the yards
  by the harbour slips south-east of it: cinders, yard tracks (east-west, or north-south by the
  slips), today's streets and later buildings on them left out.
- `tools/build_freeway_blocks.py` now also fills, in a second pass, every block within 500 m of the
  line from Harrison Avenue to the terminal where no building of about 1950 stands (as the last
  scene build kept them) and the 1951 photograph shows the ground built up, but for the floor of the
  Menomonee valley (left open: the river, coal docks and yards) and the 1951 yards: 1,852 more
  stand-ins with the first build. The curves of the junction about the roundabout at the south end
  of today's Sixth Street Viaduct (2002) and West Freshwater Way are left out.

## Overhead wire and trolley poles (December 2026)

- A trolley wire is strung under tension, so between two supports it runs straight. The
  supports (a wooden pole each side of the tracks with a span wire between them) stand 45 m
  apart on straight track and closer on curves: close enough that the middle of each straight
  run stands no more than 0.18 m inside the curve (a chord of length L on radius R has a middle
  ordinate of L²/8R), but never under 11 m apart. Period practice did the same with extra poles
  and pull-offs; one Pacific Electric note has 150 ft spans cut to 60 ft even on a 1° curve.
  The messenger sags between supports in the same vertical plane as the wire, and hangers
  carry the wire from it.
- A raised trolley pole is drawn each frame, not as part of the car. Its spring-loaded base
  swivels both ways, so the pole trails behind its base and its shoe rides wherever the wire
  is. The pole has a fixed length (Electroliner 4.25 m, coaches 4.38 m, both ASSUMED). The
  simulation finds the point on the wire, behind the base, that lies exactly one pole length
  from it. Where there is no wire (the third rail south of East Prairie Road), the coaches' rear
  pole lies back on its hook; the Electroliner keeps both poles hooked down there, as before.
- Intersections: from the map's road network, a junction of two or more named streets clear
  of the track. Where the street is busy (at least 12 buildings within 100 m and both streets
  through streets), it has corner-post traffic signals, as Chicago used about 1950: a post at
  each corner with a head showing all four ways. Elsewhere the lesser street (or both, if they
  are of a kind) has the yellow stop signs used before 1954. There are 150 signalled and 2,624
  stop-sign junctions. Junctions in built-up places get a lamp at one corner, and no street
  trees stand within 16 m of a junction. Colours of the signal posts and heads are ASSUMED.

## Corrections from play-testing (December 2026)

- Side tracks crossing our line: the map's points on our own track bed are dropped only where a
  track runs along ours. A track that crosses (the Evanston 'L' over our cut at Howard, the
  Menomonee yards under the 6th Street viaduct) keeps them, so it is whole. A cut end is eased to
  our rail height, or snapped onto one of our tracks as a switch, only where it is already
  within 2.5 m of our level. Before this, yard tracks climbed humps up to the viaduct deck and
  the Evanston line's bridge had gaps that dropped to our level.
- Crossovers between our own tracks lie at our rail height on our own structure or fill, with no
  structure of their own; an 'L' track wholly inside our track bed duplicates one of ours as
  rebuilt since (the Red-Purple rebuilding) and is left out. Before this, the crossovers at
  Wilson and north of Lawrence stood on steel inside the embankment.
- A street bridge over the line spans the other tracks alongside ours too (the C&NW beside the
  Skokie Valley line), and a long street is recognised as passing over wherever any part of it
  does (College Avenue was closed down to the ground across the tracks). A street's fill is
  drawn as earth banks sloping 1 in 1.5, with wing walls where they meet the abutments.
- The ground is cut down for a side track graded with ours however deep the hump (other side
  tracks still at most 1.5 m, so a stray piece of map does not trench the land).
- The pole line keeps to the edge of the tracks all along a stretch with bridges or walls,
  instead of stepping out to the ground and back at every street, and keeps outside the widest
  track layout nearby.
- The trains' headlights and red rear markers burn by day as well as by night.
- The Electroliner's side panels and glass beside the windscreen now follow the nose's lean;
  the panel at the corner stood up to 11 cm proud of the shell at the rear end.

## Street traffic (December 2026)

- Each through street has slots for vehicles every 45 m (main streets), 65 m, 100 m or 150 m
  (side streets), each way. How many carry a vehicle follows the hour (ASSUMED curves: weekday
  rush hours at 8 and 5; a quieter Saturday; Sunday afternoons), the kind of street, and how
  built up it is (buildings within 120 m). A slot fills or empties only when it comes round
  the end of its street, so vehicles do not appear or vanish in sight; a new run sets them all.
- What a slot carries, also by street: mostly late-1940s sedans in six colours; pickups (more
  in the country), tractor-trailers on main roads, dump trucks, city buses on main streets in
  town (ASSUMED green and cream), police cars (ASSUMED black with white doors and a red roof
  lamp; about a third flashing) and now and then a fire engine on a call, lamp flashing. No
  sound yet.
- Vehicles keep their distance, wait at a red light (and an amber they can stop for), stop at
  a stop sign before going on, stop for lowered gates, and wait where a street crosses our
  tracks without gates while any train is near. A fire engine or police car with its lamp
  going slows at junctions but does not stop.
- Signals run a fixed 60 s cycle (ASSUMED: 27 s green, 3 s amber each way), each junction with
  its own offset. The lamps on each face of the four corner heads show the colour for the
  street they face, day and night.
- Gates now come down for every North Shore train, not only the one being driven.
- North Shore trains stop at Roosevelt Road going south: the end of their service. The 'L'
  carries on south of it.

## The Loop about 1950 (December 2026)

Downtown has been rebuilt again and again since 1950, so keeping only buildings of 1950 left the
Loop full of gaps. `tools/build_loop_blocks.py` fills them from the same 1938 air photograph
(frame BWQ-8-50, which reaches north over the Loop to the river): it walks every street frontage
from Congress Street round the Loop to the river (within 520 m of the line), and wherever a free
run of 10 m or more has no standing building of 1950 (drawn from the map's own outlines) and the
photograph is built up there, it sets a building on a lot from 10 to 40 m wide and as deep as the
block allows. In the Loop proper (Wabash to Wells, Lake to Van Buren) these are office and store
blocks of 8 to 18 storeys (14 to 22 on LaSalle Street); round its edges, lofts and warehouses of 5
to 9; on narrow lots, half as high. Heights and lots are ASSUMED, from the district's character: they
are stand-ins, not the buildings that stood. 290 are set (124 in the Loop proper); 117 lots the
photograph shows open (parking, the river's edge) are left empty. Written to
`data/reconstructed_chi_loop.json`.

## The CTA's Evanston Express, to drive (December 2026)

A third train on the start screen: a CTA train of four 4000-series cars (the length is ASSUMED) on
the Evanston Express as it ran after the service revision of 1 August 1949 (chicago-l.org, Evanston
route operations): weekday rush hours only, Howard Street to the Loop and round it counterclockwise
on the outer track, then back north. Southbound in the morning and northbound in the evening it
called at Morse and Loyola; at Wilson at all times except northbound in the evening; and at Chicago
and the Merchandise Mart; then at every Loop station. The schedule is made up from that pattern:
every 6 minutes in the peak direction and 12 the other way, with running times worked out from the
distances (ASSUMED; no 1950 public timetable has been found). The sources say the Evanston service
was "entirely equipped with wood cars" in 1949; our 4000s are the cars it had by 1957.

Round the Loop the train runs down Wells and along Van Buren on our southbound line, then turns
north up Wabash. Our southbound line turns south at Tower 12 instead, so the turn is a curve of its
own: a quarter circle (about 35 m radius) from where that line runs straight along Van Buren to our
northbound track on Wabash; the cars follow it one by one. A run that starts on Wells or Van Buren
goes down them first. The cab is the front right corner of the first car. The 4000s are held to
about 50 mph (ASSUMED).

Not built yet: the Evanston branch itself, Howard Street north to Linden Avenue in Wilmette (about
4.5 miles, all stops), where the Evanston Express began. The world is one line; a branch needs the
world to carry a second line with its own ground, scenery and streaming.

### Play-test corrections, 14 December (second batch)

- **Divided roads north of Howard** (85.07 mi and elsewhere): where today's map draws a road as two
  one-way carriageways (the same name or route number, under 45 m apart), the pair is drawn as one
  two-way road on their centre line. The dual carriageways are later widenings. Slip roads
  (`*_link`) are left out.
- **The southbound Loop line** (Wells, Van Buren, Wabash) now counts as "on the line" for the scene
  builder, so the Loop fill and the street trees reach Wells Street and Van Buren too (5.90 mi).
  Trees keep 15 m from that structure.
- **North Shore trains keep behind the player.** A North Shore train that comes up behind the
  player's train on the same track (within 260 m) waits, and runs that much late.
- **Evanston Express timetable** (made up, see above): each departure is fitted among the 1949
  weekday North Shore trains. Between Howard and the Merchandise Mart it keeps at least 3 minutes
  from every North Shore train going the same way, and neither passes the other. A departure is
  moved up to 5 minutes either way to fit; 10 of the 78 found no room and were left out. On the
  express tracks the express now keeps the North Shore's pace (Howard to the Mart in about
  23 minutes, as in the 1949 timetable), not the slower 'L' pace assumed before. There were no
  block signals on the 'L' in 1950, so the timetable is what keeps trains apart; a motorman who
  runs early must watch for the train ahead.
- **CTA trolley poles.** The 4251-4455 cars carry a trolley pole at each end, drawn on their own.
  Where there is overhead wire (north of the third rail's end, and on the Evanston line when it is
  built), the trailing pole of each car goes up to the wire; the other stays on its hook. Pole
  length 4.2 m, base 2.9 m from the car's middle: ASSUMED.

### Play-test corrections, 14 December (third batch)

- **Joints between straights** (58.6 mi heading south, and elsewhere north of Howard): the
  straightener fits straight pieces to the mapped roadbed (within 0.8 m north of the state line),
  and where two met at a small angle the joint was eased over only about 50 m, which reads as a
  bend when one looks down the rails. Where a joint is isolated (under 2 degrees, straight track for
  200 m either side) it is now eased by a circular curve as long as the straights allow, radius up
  to 30 km, provided the curve stays within 0.3 m of the line (61 joints; the line moves 0.27 m at most). Not on the 'L', where the
  structure's angle points are real. Through 57.2-58.4 mi the line is 1-3 m from the old roadbed
  (today the Kenosha County bike trail).
- **The C&NW freight track beside ours** (24.57 and 24.92 mi, the Skokie Valley line): it was
  levelled only 2.5 m either side, and the ground's humps between the strip's survey points (up to
  11 m apart) covered it in places. Tracks graded with ours are now levelled 8.5 m either side. The
  C&NW track had no overhead: the C&NW never electrified.
- **The Sixth Street Viaduct, Milwaukee** (92.94 mi): today's viaduct (2002) splits into two
  halves with a ramp down to Canal Street, and those pieces ran beside the line. The 1908 viaduct,
  which carried the North Shore in the street, crossed the valley as one straight bridge: the
  split halves (6th Street pieces over 12 m from the line, between 92.6 and 93.4 mi) are left out.
- **Train lamps by day**: lamp lenses are lit by night only; a train's headlight and markers now
  burn day and night (a lamp alpha of 1/255 in both renderers), so the Electroliner's headlight
  and markers read as lit in daylight, not only as a faint halo.
- **Interiors seen from outside**: by day a car's interior lies in its own shadow, so it is drawn at
  0.42 of the daylight when seen through the windows from outside (full at night, when the car's
  lamps light it). The motorman's compartment wall behind the Electroliner's windscreen no longer
  shows as a bright plate. The start screen's Electroliner picture is rendered afresh from the
  current model (58.6 mi, headlight burning).
- **The sky was missing** (stars, moon, planets, the blue gradient and the sunset glow) since the
  near and far drawing layers were split: the sky dome, 50 m round the eye, fell inside the far
  layer's 120 m near limit and was clipped. It is now drawn 600 times larger (30 km), inside that
  layer.
- **Traffic signals, after the counts of the time.** Chicago had about 960 signalized
  intersections in 1941 (Tribune, 2 Nov 1941: "about 4,000 stop and go signals at 963
  intersections"), 720 City and about 300 Park District in 1943 (Tribune, 10 Feb 1943), 1,300 in
  1955 (Public Safety, Jan 1956), 1,500 in 1956 (Traffic Engineering, Feb 1956) and close to 1,900
  in 1959 (Traffic Engineering, Sep 1960): some 1,100-1,250 in 1950, under half of today's 2,800-3,000
  (Inspector General's audit, 2020). Every Loop corner was signalled and worked from City Hall
  (49 in 1926, 78 on the cable system in 1955). Elsewhere signals stood at most crossings of two
  half-mile or mile arterials and the busy diagonals, about two a mile along an arterial (Archer
  Avenue, 1944: "more than a score of traffic lights" in some 9-10 miles); the quarter-mile
  spacing came in the later 1950s. Side streets entering a through street had stop signs by law
  (Traffic Code of 22 Dec 1950, sec. 27-52). The suburbs and the Wisconsin towns had theirs in
  their business districts and at main crossings (no count found; Milwaukee today about 770).
  The rule: every corner in the Loop (between the river, Congress Street and Michigan Avenue);
  in Chicago, every crossing of two main streets or arterials (primary, secondary or tertiary
  today: many of Chicago's arterials are classed tertiary), and near the Loop a main street at
  every crossing; in the suburbs and Wisconsin, crossings of two main streets, or of arterials among
  30 buildings within 100 m. Elsewhere stop signs on the lesser street. Along the line: 119 signals
  in the Loop, 231 Roosevelt Road to Chicago Avenue in all, 59 on the North Side (about 2 a square
  kilometre, the city's average of 1950), 3 Howard to the state line, 41 in Kenosha, Racine and
  Milwaukee. Sources in docs/REFERENCES.md.
- **16.99 mi, the Evanston 'L' over our cut north of Howard**: today's map tags those tracks as
  bridges, so they were drawn as steel elevated with bents, whose columns stood on our cut's
  slopes. Within 2 km north of Howard the 'L' and the yard leads now stand on fill, behind
  concrete walls within 30 m of our line, crossing our cut on a single span with no columns in our
  track bed (no side track's bents may stand there anywhere).
- **Evening traffic**: the streets stay busier into the evening (weekday 8 p.m. at 64% of the rush
  hour, was 42%; Saturday night the busiest evening), as city counts of the time had it, ASSUMED
  shape. Buses run to their schedules: thinner in the evening and at night, but there. The busiest
  streets carry a little more at every hour.
- **Lamp halos**: street lamps and station lamps have a soft halo about the bulb after dark (crossed
  discs, so it reads round from any side), as well as the pool of light below.
- **The North Side's rebuilt lots** (11.3-11.5 mi and all along the 'L'): a lot rebuilt since 1950 among
  older buildings now carries a period stand-in on its footprint (a flat, or an apartment block of
  three or four storeys, brick, undated; 1,273 lots). Buildings backing onto the 'L' structure were
  left out wherever any part came within 7.5 m of our track; north of Chicago Avenue they are
  kept if they stand 1.5 m clear, and a wall within 3 m of the outer tracks is set back to that line
  (the map's footprints and tracks are good to a metre or two). Near Addison a whole row east of
  the tracks had been missing.
- **The North-South Freeway beside the line south of Harrison Avenue** (88.8 mi): the blocks the
  freeway took are rebuilt from the 1951 Milwaukee County air photograph as they were north of
  Harrison Avenue, now from College Avenue (42.930 N) to the terminal.

## The Electroliner's roof, nose and cab; the coaches' ends (15 December 2026)

- **Roof.** One height from end to end (3.70 m above the rail in the model), falling only over the
  last 1.3 m to the brow of the windscreen. Earlier builds raised the whole width of the roof
  behind each cab into a "fairing"; a photograph of a scale model from above, supplied by the
  project owner, shows that the raised part is only a narrow board down the middle, a little
  wider than the trolley poles and their bases. It is now a board 0.72 m wide at its foot and
  0.58 m at its top, 0.14 m high (to the 12 ft 7 in overall height), sloped off at the end
  toward the cab. The board's exact width and length are ASSUMED from that photograph.
- **Nose in plan**, measured from the plan on the CERA fold-out drawing (123 pixels to the
  metre): a circular arc of 1.08 m radius about the centre line, then a straight taper of
  17.4 degrees out to the full width at about 1.9 m behind the tip. The earlier nose was a
  smooth power curve, which made the front too pointed and gave the sides no flat to carry the
  windows drawn there.
- **Windscreen.** Three flat panes, as the photographs show and as wipers need: the centre one
  across the front (0.68 m wide), and one each side set back at about 36 degrees, from 0.5 to
  0.93 m behind the tip. Each pane is a plane through its opening in the curved shell, leaning
  back as the shell does; the shell's curve is made up round it with a reveal and a bright
  frame. Narrow posts stand between the panes and a broad solid post at each corner.
- **Motorman's side.** Behind the corner post the drawing has the motorman's door, 1.22 to
  1.86 m behind the tip, with a window in it. The model had a solid green panel here, which
  is what blocked the view out of the cab to the right; it is now a door with a window one can
  see through, from inside and from outside. The other side has the large window on the taper
  that the photographs show.
- **Cab.** The motorman's compartment takes the right-hand side of the nose: a partition runs
  diagonally back from the post between the centre and left-hand panes, then straight back
  beside the aisle as the cab's door, to a cross partition behind the seat. The partitions'
  lines are from the plan; that they are glazed above the waist is ASSUMED (the photographs of
  the interior supplied do not show them squarely). The motorman's eye is 0.70 m right of the
  centre line and 1.50 m behind the tip, by the door window. The broad corner post does hide
  part of the view ahead and to the right, as it would have.
- **Coaches and 'L' cars.** The lit floor and ceiling inside the 700-series coaches and the
  4000-series 'L' cars were plain rectangles, whose corners stood out through the drawn-in ends
  of the shell and glowed at night; they now follow the shell's outline. On the coaches the roof's
  hood over each platform draws in further than the corners of the body, and the lit ceiling
  showed through the gap from above; the shell is now closed at the eaves.

## Source tags on every building (15 December 2026)

Every building drawn now carries tags saying what it rests on. Tags do not exclude one another:
a building has every one that applies. `tools/sources.py` defines them, `src/scene.h` repeats the
values (`SRC_*`), `data/howard_dempster_buildings.csv` lists them per building in its `sources`
column, and `data/landmark_sources.csv` lists them for the hand-built landmarks.

Why we take it that a building stood there about 1950:

| tag | meaning |
|---|---|
| `record` | a public record (the assessor) dates the building to 1950 or before |
| `district` | no record for the building itself; its district was built up by 1950 (a deduction from public data) |
| `air-photo` | a period air photograph shows a building, or a built-up block, here |
| `period-map` | a period map or plan shows it |
| `written` | written sources: histories, registers, encyclopedias |
| `assumed` | assumed from its surroundings, with nothing direct |

What its outline and look rest on:

| tag | meaning |
|---|---|
| `outline-today` | outline from today's map: it still stands, or today's building on the lot lends its outline |
| `record-type` | type, storeys or wall material from a public record |
| `outline-air-photo` | outline or position measured on a period air photograph or map |
| `photographs` | modelled with the help of photographs |
| `drawings` | modelled with the help of architectural drawings or measured surveys |
| `described` | massing built by hand from cited heights, storeys and descriptions (the landmarks) |
| `invented` | a generic building of its period and district stands in: a **reconstruction** |

Counts after the photo survey (docs/PHOTO_SURVEY.md): 103,438 buildings and 193 landmarks.

| tags | buildings | what they are |
|---|---|---|
| `record+outline-today+record-type` | 47,209 | standing today, dated 1950 or before by the assessor |
| the same with `air-photo` | 16,158 | and seen on a period air photograph |
| `air-photo+invented` | 25,280 | reconstructions on ground a period air photograph shows roofed |
| `air-photo+outline-today+invented` | 2,213 | dated after 1950 by the record, yet a roof of the same outline is on the photograph: today's outline stands in |
| `district+outline-today` (some with `record-type`) | 8,611 | standing today, no year on record, in a district built up by 1950, where no photograph settles it |
| `air-photo+outline-today` (some with `record-type`) | 2,299 | no year on record, seen on a period air photograph |
| `district+...+outline-today+invented` | 688 | North Side lots rebuilt since 1950: a building of the period on today's outline (272 of them roofed on the 1938 photograph) |
| `assumed+outline-today` | 497 | Wisconsin, open country, no year: taken as farmsteads |
| `period-map+outline-air-photo` | 457 | Racine, from the Sanborn map of 1933, with the surveyors' outlines |
| `period-map+outline-today` (some with `record-type`) | 20 | Racine, no year, on the 1933 map |
| `air-photo+outline-air-photo` | 6 | freight houses traced from the 1938 air photograph |

- **Hiding by tag.** `World::hideSrc` is a mask of tags; a building carrying any of them is left
  out. `sim_hide_sources(mask)` and the page's `el_hide_sources(mask)` set it, ready for a settings
  menu. For now the `N` key hides and shows the reconstructions (`invented`, 28,181 buildings);
  `U` still hides the buildings with no year. Landmarks carry tags but are not hidden by the mask.
- **Landmark tags are derived, not hand-entered.** Each landmark's data file lists its sources as
  web addresses and says what its position rests on; `tools/sources.py` reads those and tags by
  the kind of page (today's map, an air photograph, a fire-insurance map, a measured survey, a
  written page). A photograph printed on a written page is not counted as `photographs`, so that
  tag is under-reported: 17 of 193 carry it, 2 carry `drawings`.
- **What the tags do not say.** `air-photo` on a reconstruction means the block was built up on
  the photograph, not that each house was seen. The Illinois photographs are of 1938, twelve
  years before the model's date.

## Corrections from play-testing, second list (15 December 2026)

- **Road bridges over the river.** A bridge's two ends took the height of the ground under them,
  which beside a river is the blurred bank (the ground grid is 25 m): both ends fell to the water.
  Each end of a bridge over lake-level water now takes the highest ground within 60 m beyond it
  (the street's level), and the streets within 90 m of such a landing are held up to it, falling
  away at 2%. ASSUMED levels: the real bridges' deck heights are not looked up.
- **Water.** Every water body is at the lake's level (175.4 m) with one flat surface; the ground
  under it is a bed 1.5 m down in ground colour, so a bank is ground-coloured down to the water
  line everywhere. Trees, stand-in buildings and later riverwalk paths that fell in the water are
  left out. The banks are still as blurred as the 25 m grid: no quay walls are built.
- **Howard yard leads (16.97 mi).** A yard track crossing our cut is judged by its own level, not
  ours, and is carried over on a span where it is 3.5 m or more above the rail.
- **Side tracks.** Their shoulders run from ballast through cinders to the ground's own colour at
  a foot set on the ground, as the main line's do (no brown bank). North of Howard a track beside
  ours stands on fill, not on steel bents. Where it lies inside one of the main line's bridge
  spans it gets the same plate-girder bridge and abutments. A piece that duplicates one of our own
  tracks (within 0.9 m and 0.6 m of level) is not drawn: it fought the main track's bed.
- **Stations and streets.** A station's platforms are moved clear of every street drawn across
  the line, gated crossing or not (Taylor Avenue, Racine, slants across and had been missed), and
  55 m clear of a railway bridge span (Dodge Avenue, Highmoor, Deerpath, Downey's, Drexel,
  Oklahoma Avenue). ASSUMED side, as before. A street that slants across the line in a run of
  under 55 m is a grade crossing; only one lying along the roadbed is left out.
- **Roads kept.** The pruning of side streets "later than 1950" judged a road in the 120 m pieces
  it is drawn in, so the mile roads of Racine County went and two stations had no road. A road is
  now judged by its whole length (ways of one name joined end to end: straight for 800 m or more
  is an old road); any street reaching within 140 m of a station is kept; and so is any street
  with a reconstructed building on it.
- **Flat roofs.** The roof's corners were taken in the wrong order, so every notch of an L- or
  U-shaped building was roofed over. Fixed; where no clean ear is left the corner with fewest
  points inside is cut.
- **The bend at 8.9 mi.** Buildings (kept and reconstructed) reach 1,000 m from the line between
  s 12,700 and 14,950, where the track turns and the edge of the strip came into view.
- **Camera.** The free look and the camera are reset whenever a run is started.

## Milwaukee: track in the street (15 December 2026)

From Harrison Avenue to the north end of the 6th Street viaduct the street and the two tracks in
it are drawn as one piece (`build_street` in `src/world.cpp`); today's map's South 5th and South
6th Streets stay in the scene for their traffic and junctions but are not drawn as roads
(`ROAD_WITH_TRACK`).

| stretch | from Harrison Avenue | kerb to kerb | paving | notes |
|---|---|---|---|---|
| South 5th Street, Harrison to Greenfield | 0 - 2,215 m | 14.6 m (48 ft) | brick, red-brown | parking at both kerbs |
| private right-of-way, 5th at Greenfield to 6th at Scott | 2,215 - 2,500 m | - | ballast | the line's own pole line |
| South 6th Street, Scott to the viaduct | 2,500 - 3,355 m | 15.6 m (51 ft) | asphalt, the tracks in a concrete strip | parking, a lane outside each track |
| 6th Street viaduct | 3,355 - 4,115 m | 12.4 m (four lanes) | concrete | tracks in the inner two lanes, a walk and parapet each side |

What is from the research (period photographs by J. Puta and others on Wikimedia Commons, The
Trolley Dodger, american-rails.com; Middleton; CERA): double track in the centre of the street
throughout with right-hand running, cars using the track lanes; the widths to within a few feet;
brick on 5th, a concrete track strip in asphalt on 6th, concrete on the viaduct; rails flush; one
trolley wire over each track hung from span wires between poles at both kerbs, no poles between
the tracks, the poles about 28-30 ft high and 100 ft apart, some carrying street lanterns; the
block of private right-of-way between the two streets; no platforms or islands at the stops.

ASSUMED: the exact widths; the sidewalks' width (2.5 m; 1.6 m on the viaduct); which poles carry
lanterns (every other pair, alternate sides); how many cars stand at the kerbs (two slots in
five, the same day and night); the viaduct's structure (the 1908 steel viaduct is drawn as the
generic steel bents of the 'L' widened to the roadway, with a plate girder under each edge and a
concrete parapet: not its real form). Cars moving on these streets follow today's centre line
and do not yet keep clear of a train in the street.

## The district west of the bend at North Avenue (8.9 mi), and where the photo reading fails (15 December 2026)

- The trained reading of the 1938 photograph (docs/PHOTO_SURVEY.md) fails in the inner city: in 21
  tiles it scores fewer than 45% of the buildings known to be older than the photograph as roofed
  (the frames are darker there and the blocks solid masses of roof), and in tiles beside them few
  dated buildings are left to test it. In those 43 tiles (`BLIND` in `tools/build_photo_blocks.py`)
  a free lot along a street now counts as built up where the photograph is busy (brightness
  spread of 14 or more over about 25 m), and the second pass (roofed patches off the streets) is
  not run. ASSUMED: that the district was built up solid in 1938, which the photograph bears out
  by eye. This added about 1,800 stand-ins on the Near North Side.
- West of the bend the photograph shows the North Branch, the canal and Goose Island: plants,
  lofts, a rail yard and the two gas holders of the Peoples Gas works at Willow Street. Nine
  plants and lofts are traced by eye (`data/bend_1938.json`: outlines good to 10-20 m, storeys
  guessed from shadows, described not named), the yard along the canal is kept clear of
  stand-ins (its tracks are not drawn), and the holders are landmarks (`data/demolished.json`: the
  researched holder moved about 100 m to its place on the photograph, a second added; diameters
  traced, heights assumed).
- Not done: Goose Island's own yards and smaller works; a park of today on ground that was built
  up in 1938 is still drawn as a park.
- **20.55 mi, the third track over the underpass south of Oakton Street** (15 December 2026): a
  track running beside ours through one of our own bridge spans (within 30 m, parallel) now
  holds our rail level for the span and 30 m either side. The map's bridge tag had given it a
  structure's height of its own, a 1.5 m hump. Checked at every short span north of Howard
  Street: the two left off our level are a junction track at North Chicago and a track that
  passes under our bridge at Milwaukee.

### Milwaukee's streets: corrections after play-testing (15 December 2026)

- The speed boards are small models set where they stand, like the block signals. Built into the
  one mesh that holds the stations, 150 km from its origin, their lettering fought the board (the
  coordinates are good to about 1.6 cm there). In the streets a board stands on the sidewalk at
  the kerb.
- The ground is cut down under the whole street (kerb to kerb and the walks), not only about the
  tracks: at the south end of the viaduct the natural ground stood up to 0.8 m above the rails and
  showed through the roadway (92.93 mi).
- A street piece of today's map is left undrawn only if it lies wholly within a stretch drawn
  with the track. One that reaches past its end is drawn as a road still: 6th Street south of
  Scott Street had vanished where the track leaves it for the private block (92.38 mi).
- Vehicles going along these streets keep to their own side of the tracks (`world_street_lane`):
  in the lane outside the track on 6th Street and the viaduct; on 5th Street, where the kerbs were
  parked up and traffic used the track lanes, as far out of the track as the parked cars allow.
  They followed the map's centre line before, which put some in the oncoming track's lane. They
  still do not wait for a train or get out of its way.
- On 6th Street there are two strips outside each track: the lane, and the kerb's parking.
- Vehicles "stuck on the tracks": a street running along the track whose mapped centre line
  wanders across the middle of the tracks was taken to cross them there, and its traffic halted
  at each such place whenever a train was near. Such places no longer count as crossings. South
  5th Street is drawn 48 ft wide (the top of the researched 44-48 ft) so that a moving car fits
  between a train and the cars at the kerb.

## The track moved onto the old roadbed (15 December 2026)

Where the track is gone the line follows today's map of the old right-of-way (OpenStreetMap's
abandoned railway, a trail in places). Play-testing north of Racine found the track riding the
side of a bank that was plainly the roadbed. Checked against the elevation data (USGS 3DEP, about
3 m): a cross-section of the ground every 25 m from Dempster Street to Milwaukee, 40 m either
side of the line, and in each the centre about which the ground is most nearly symmetrical and
level (a roadbed is a level shelf on a bank or in a cutting). Where the bank or cutting stands
0.8 m or more above or below the ground beside it the centre can be read.

- For most of the line the reading puts the roadbed's centre 2 m left of our northbound track:
  midway between our two tracks, as it should be.
- From 71.9 to 76.7 miles (Horlicks Road to Five Mile Road) it lay 4 to 13 m further west: at
  75.2 miles the bank's level top, 12 m wide and 5-7 m high, lay 8 to 20 m left of the northbound
  track, which rode its east slope. After the move the reading there is 2 m left of the northbound
  track throughout.
- Low banks (half a metre to a metre, a ditch each side) need a different reading: the centre of a
  level shelf that stands above both its flanks, or below both. And today's map gives a second
  witness: the North Shore Trail is laid on the roadbed. From 62.0 to 64.6 miles the trail runs
  8-9 m west of the mapped line and the low bank agrees; from 77.1 to 83.6 miles the trail runs
  11-15 m west and the ground agrees at most stations; at 65-69 miles both sit on the line. The
  mapped "abandoned railway" itself wanders that much against the trail.
- Applied (`data/roadbed_shift.json`, in `tools/build_route.py`, eased in and out, never more than
  13 m): 62.0-64.6, 71.9-76.7, 77.1-83.6 and 84.1-86.5 miles, 26.5 km in all, every one to the
  west. The last rests on the ground alone and on fewer stations: the least sure.
- NOT applied: the Skokie Valley, where the same readings jump from side to side (the Chicago &
  North Western's bank beside ours, low ground, the trail not on the roadbed everywhere): nothing
  consistent to follow. South Upton to Lake Bluff and North Chicago Junction: junctions, where
  other banks confuse the reading. Racine and Milwaukee: the trails there are on streets.
- The shift is stored against places on the line as the map gives it. If the mapped line is ever
  re-derived differently the file must be made again.
- Checked after the rebuild: the trail now runs 2.3 m left of the northbound track at 62-67 and at
  79.5-81 miles (it ran 8-15 m left), and the ground's own reading at the places first read by
  eye is 2 to 4.5 m left. Green Bay Road at Lake Bluff (39.8 mi), which the elevation data shows
  crossing on a bank 4 m high, is a bridge over the tracks again.
- Roofs: a pitched roof only on a house or garage up to 13 m across and 330 m2. 262 larger
  buildings that today's map gives no type for (a mill at Kenosha, a hall at Zion) had been given
  a house's roof, with a ridge as high as the building was wide.

## Streets meeting streets; the 'L' embankment's bridges (16 December 2026)

- **Streets meet on the level.** A street took its height from the ground under its own centre
  line alone, so one coming down a slope to another reached the other's level only at the other's
  middle. A street is now at the junction's level all across it and a metre beyond its edge, and
  eases to its own grade from there at 8% or less (`world_road_ground`, every mapped junction).
- **Where the track lies in the street (Milwaukee)** a street that meets it is brought to that
  street's level by the edge of its walks and is cut off at its kerb: nothing is drawn across the
  through street, which is one piece with its track. The kerb and walk are opened for every
  street that comes in, whether or not the map's junction list has it. Before, a crossing street
  was drawn straight through, raised to the rails like a level crossing, over the paving.
- **The North Side embankment.** Its height is the surviving bank's own (the elevation data):
  rails about 5.4 m over the streets it bridges, a metre lower than the steel structure's 6.3 m.
  Left so: the bank's street bridges are shallow through girders, the structure carries its track
  on deep ones. Six bridges whose reading came out lower (4.7-5.2 m, at 13.2, 14.4-14.9 and
  15.5 miles) are lifted to 5.3 m.

## Switches, junctions and side tracks as one piece of track (15 December 2026)

Until now a side track was a separate thing tacked onto the line: its own narrow trestle on the
'L', its own ties laid through the main track's ties, a straight line off the main at the angle
the map draws a switch. From 0.1.69:

- **One way of drawing track.** Side tracks (src/world.cpp, `build_branches`) are drawn by the
  measures of the route's own: the same ballast and mottle, ties at the same pitch, the same
  rails; on the 'L' the same solid deck under each track, the same brown girders beside it, bents
  of the same members (cross girder, 0.4 m columns, curved knee braces). Where decks overlap at a
  junction they are one floor: Tower 12 (5.42 mi), Tower 18 (6.40 mi), Clark junction (11.0 mi).
  A side track's bed lies a few millimetres under the route's so that where two overlap one shows.
- **Curves are curves.** A side track is a cubic through its points (7.62 m apart), cut into as
  many as eight pieces where it bends sharply (the 90 ft curves of the Loop), instead of a polygon.
- **Switches.** All the tracks near a section are indexed as it is built (`tracks_near_build`).
  Where tracks lie within a tie's reach of one another (2.75 m between centres) the senior one
  (ours, then the route's others, then side tracks in file order) lays long timbers under all of
  them, square to itself, and the others lay none (`tie_extent`). A track that ends on another
  leaves along it (`join_dir`): today's map draws a switch as a straight line off the main at the
  frog's angle, which showed as a kink. Rails are drawn unbroken through a switch; frogs, guard
  rails and point blades are not modelled.
- **What gives way.** The third rail is broken where another track comes within 1.75 m of it; the
  plank walk and railing of the 'L', the coping and railing of a retaining wall, a spacing board
  and the standing girders of an ordinary bridge are left out where a side track crosses their
  line; no bent column of a side track stands within 2.2 m of another track or in our own bed.
- **The route's four tracks** (tools/build_route.py). The middle pair had been dropped wherever
  the map's tracks pinch together on a curve, leaving gaps in a track at 9.35, 11.8 and 15.3 mi.
  They are carried across now and the outer tracks moved out to keep 3.3 m between centres. Each
  middle track begins (9.16 mi) and ends (16.72 mi) with a switch: over 60 m it leaves, or joins,
  the track beside it. The positions of those switches are where today's map starts the tracks;
  the real crossovers of 1950 are not known (see "Signals, blocks and switches").
- **Built since 1950.** Ways carrying a `start_date` after 1950 are left out
  (tools/build_branches.py): the Belmont flyover of 2021 had been drawn beside Clark junction.
- **Yards.** A yard's tracks lie on one plane: each point at the middle height of all yard track
  within 60 m (213 km of yard track), the ground cut to them, and one bed of ballast from track to
  track where tracks lie within about 9 m of each other. Howard yard's layout is today's map's.
- **The ground beside a side track** is stained as beside the route's own: beyond the shoulder's
  foot, cinders and ballast thin out over 3.6 m into the ground's colour (a faded strip laid on
  the ground).

Known and left: at the south end of Howard station a small gap in the ground and a dithered strip
beside the east track (both older than this change); switch positions and crossovers remain the
map's, not 1950's.

Also in 0.1.69: a building keeps its windows if it stands within 150 m of the southbound line
round the Loop (Van Buren and Wells Streets), not only within 230 m of the line distances are
measured from: the buildings along those streets had been bare. And a running track of the 'L'
that today's map draws within 6 m outside our outermost track, alongside it, is taken for ours as
rebuilt and left out (south of Howard): at Roosevelt Road the map's southbound track, spread about
the island platform of 1993, had stood beside ours as a third track joined to nothing.

Open, and older than 0.1.69 (the same on 0.1.68): the Wilson to Howard test drive reports 32
places-and-moments where the ground under a bridge stands less than 4.6 m below the rails, at 14
bridges between 12.9 and 16.7 mi. Most are the southbound track over the ends of a skew bridge,
where the abutment's slope lies under it; under our own track at the Howard Street bridge
(s = 26860) the ground is only 2.4 m down, which is a real fault in the ground there.

### Junctions: straight tracks run straight (0.1.70, corrected in 0.1.71)

Every track that leaves ours on the map leaves the MAP'S version of our track, and our line is
not the map's line. Two different things were hiding in that:

- **Along plain track** ours is smoothed and its four tracks spaced out, so it lies up to 0.8 m
  (the southbound track up to 2 m) from the map's. tools/build_branches.py goes through the
  tracks twice: first to find the map's copies of our own tracks (a whole length between
  switches that runs along one of ours within 3.2 m: 40 lengths) and from them how far the
  map's track lies from ours at each station; then with every point near our line moved by that
  much. The copies fall on our tracks and are dropped, and each switch lies on the track it
  leaves.
- **Where our line turns a sharp corner** (Tower 18: a 90 ft curve) the map and ours agree
  outside the curve; through it ours is a longer, eased curve that leaves the straight some
  metres before the map's switch. Nothing is shifted within 30 m of a curve of ours sharper
  than 80 m radius: the map's straight track there IS the straight track, and moved over to
  our curve (0.1.70) it had a jog in it. Instead a track that runs straight on from ours is
  carried back along its own line to where it meets our track and runs with it. The map's copy
  of our own curve (a short length, both ends by the same track of ours, never 6 m from it) is
  dropped.

Where several of the map's tracks end at one point, only the one most nearly along our line is
joined to our track; the others leave it at that point. A track leaving ours is kept from the
switch itself, not from where it clears our bed.

What Tower 18 has, all of it today's map's: from the Lake Street side each of the two tracks
goes straight on to the Lake Street line, left on a double-track curve to Wells Street south,
and right on the route's own double-track curve to Wells Street north; Wells Street runs
straight through; and a double-track curve joins Wells Street south to Lake Street west. There
is no curve between Lake Street west and Wells Street north on today's map (no service ran that
way). The scissors crossovers the map has between our two tracks within 130 m of Tower 18 are
left out, to keep the junction simple; whether they were there in 1950 is not known. Tower 12
(Wabash and Van Buren) has both of its curves.

On the 'L' no walk or railing is drawn within 16 m of where a side track runs: a junction is
track on its deck and nothing else.

### Switches as curves; stubs; crossings kept clear (0.1.73)

- **Switches are curves** (tools/build_branches.py, "switches are curves"). Wherever a length of
  track ends on another track, its first 24 m are redrawn as a cubic that starts along that track
  and comes round to the length's own direction; a length under 60 m joined at both ends (a
  crossover, a connecting curve at a junction) is redrawn whole, as one curve out of the line of
  the first track and into the line of the second. 741 lengths, moved up to 1.8 m. A real
  crossover is two turnouts back to back with a straight between the frogs; the straight is not
  modelled.
- **"Skokie Swift"** is today's name for our own line from Howard to Dempster Street: ways of
  that name are left out. Its spread tracks and crossovers at the Dempster terminal (1964 and
  after) had been drawn as a switch off our track at 21.65 mi leading nowhere.
- **The Chicago & North Western at Dempster Street.** Today's map brings its track over onto our
  roadbed in the last 370 m before Dempster Street. A steam railroad's or abandoned line's track
  is not kept within 6.5 m of our outer tracks there, and the track put back beside ours north of
  Dempster starts 245 m south of it, where the map's turns in.
- **Stubs.** A length under 200 m that leaves another track and ends in mid-air, and is not a
  siding, spur or yard track, is left out.
- **Level crossings are kept clear** (src/traffic.cpp). A vehicle does not start across a
  crossing unless it can stand clear beyond: a stop line just past the tracks, or the back of a
  queue, that would leave it standing on the crossing is taken as a line before the crossing.
- **Lamps under station canopies** hang 0.45 m below the canopy on a rod, with a smaller halo.
  Reported as vanishing up close in the browser; not reproduced in the reference renderer, so
  this is a precaution, not a confirmed fix.

### 0.1.74: the page's blend state; the C&NW bridge in Milwaukee; gable ends

- **The page never switched blending or the depth bias off** (web/electroliner.js, gfx_draw).
  Since 0.1.2 the line that turned them off for an opaque draw had ended up inside a comment on
  the line above. After the first see-through draw of a session everything opaque was drawn
  blended (so a lit window, whose alpha holds the hour its lamp comes on, was mixed with the wall
  behind it) and with whatever depth bias the last see-through draw had left: with the bias on, a
  station canopy seen from below at a shallow angle came a few decimetres nearer and covered the
  lamps hung under it and their halos. The reference renderer (tools/shot.cpp) never had the
  fault, which is why renders did not show it. Checked in a browser (software GL) before and
  after: lamps and lit windows brighter, nothing else changed by day.
- **89.80 mi, the Chicago & North Western under the line.** The railway's two tracks cross under
  the line on the skew south of Oklahoma Avenue. The line's bank there is gone and the bridge was
  listed but failed the "ground drops 2 m" test (the ground is low for 270 m, not just at the
  bridge), so the line sagged to 3 m over the railway and its tracks were drawn up and over ours.
  `RAIL_UNDER` (a railway that still runs under the line is bridged whatever the ground shows) and
  `GONE_FILLS` (the line carried level between the surviving ends of a bank) in
  tools/build_route.py: rails now 6.2-7 m over the railway, a 54 m span.
- **Gable ends** took their normal from the triangle, which came out facing inward as often as
  not: a gable in shade was lit as if in sun. They take the end wall's own normal.

## CTA trains on their own routes over the branches (0.1.75)

The services, their tracks and their ways round the Loop are from docs/CTA_ROUTES_1950.md (the
research, with its sources and its open questions).

- **Courses** (tools/build_cta_paths.py -> src/gen/cta_paths.cpp; run after
  tools/build_branches.py). A course is a line through the tracks as drawn: the route's own tracks
  and the side tracks, joined wherever one track ends on another. It is the shortest way through
  that network between a few named places, a train never reversing at a switch. Each point carries
  the speed allowed there (1.1 m/s2 sideways: 12 mph round the Loop's corners) and, where it lies
  on one of the route's own tracks, which and how far along.
  - **Ravenswood**: in from the far end of the branch at Clark junction, down track 1, round the
    Outer Loop (Wells, Van Buren, Wabash, Lake), back up our own track, over to track 3 by the
    crossover north of Belmont and across tracks 2 and 1 to the branch (21.2 km, 28 calls).
  - **Lake Street**: in from the west along Lake Street, round the Inner Loop and straight out
    west through Tower 18 (5.7 km, 10 calls). Today's map gives no curve from the Lake Street
    eastbound track to the Inner track on Wells: the course turns onto the Outer track and crosses
    over at the scissors south of Lake Street, and westbound trains use 130 m of the eastbound
    track before the first crossover. NOT AS IN 1950, when Tower 18's own layout did both.
  - **Garfield Park, Douglas Park, Logan Square** ("Metropolitan"): their structure west from
    Tower 8 is long gone and not drawn. They make a circuit of the Inner Loop from Wells and Van
    Buren, coming on and going off there only when the player's train is more than 550 m away.
  - North-South trains are as before (the middle tracks, by distance along the route).
  - NOT MODELLED: the Evanston Express as a computer-run train; Ravenswood trains on the Inner
    track late evenings and Sundays; the North-South on the South Side 'L' south of 17th Street;
    stations on the branches themselves (trains run through to the end of the drawn track).
  - All trains are 4000-series cars (the Ravenswood ran wooden cars in 1950). Intervals on the
    courses are ASSUMED: see PATH_EVERY in src/cta.cpp.
- **Starting.** Seventy-five minutes of service are run before the player sees anything, so every
  line stands filled, its trains spread out; a train comes on only at the far end of its track.
- **Keeping apart** (src/cta.cpp, survey/sight/step_path). Each train knows the rails it stands on
  and the 220 m in front of it. A train stops short of another standing on its course ahead; of
  two making for the same rails (a switch, a crossing, the shared 130 m at Tower 18) the nearer
  goes; a train coming the other way is given the whole of the shared rails; North-South trains
  do not wait, but hold for a Ravenswood train already crossing in front of them at Clark
  junction. Checked by running 25 minutes at five times of day and measuring the least distance
  between cars of different trains (3.1 m: trains passing on the next track).
- **The player's train.** A train on a course stops behind the player's train on its rails, waits
  at a junction rather than come onto or across the player's track within 350 m ahead of it (a
  mile, once the player is moving: the local follows the express), and, if it is ahead on the
  player's own track and the player comes within 450 m, skips its stops and runs on ahead until
  it turns off. ASSUMED behaviour: see the note on express tracks in docs/CTA_ROUTES_1950.md
  (Chicago Avenue to Armitage had four tracks in 1950, not modelled).
- **Clark junction.** The Ravenswood's old northbound track, a siding off track 2 on today's map
  since the flyover of 2021, is running track again and is carried back to track 3
  (tools/build_branches.py).
- **Lake Street west of the Loop.** Buildings and streets are taken in a strip 210 m either side
  of the Lake Street 'L' for 1.85 km west of Wells Street (VIEW_STRIPS in tools/build_scene.py),
  beyond the 520 m taken either side of our own line: the view down the structure from a train
  on the Loop ended in open ground.
- **42.49 mi.** A siding beside the line humped 2.3 m: the embankment of a road bridge of today in
  the elevation data. A hump or dip under 260 m long in a track running beside ours no longer
  takes it off our grade (tools/build_branches.py).

## Passing tracks, overtaking, and the signals of both tracks (0.1.76)

- **What the timetable says.** In the public timetable as modelled no train is overtaken on the
  line north of Howard: a southbound Electroliner is never closer than 18 minutes behind the
  train ahead, a northbound one never closer than 4 (and that for the last mile and a half into
  Edison Court). A train is caught only when the player's train gains on its time: driven at the
  speed limits a southbound Electroliner reaches Howard about 22 minutes early and comes up
  with No. 708, a local from Lake Bluff, about mile 21 (tools/shot.cpp, NSLLIST).
- **Passing tracks.** CERA Bulletin 107's track maps name them: "Passing Track" at Six Mile
  (1917), Four Mile (1931), Racine (1912), Winthrop Harbor (1931), Zion (1931) and Northfield
  (1929-36), "Siding" at 51st Street in Kenosha (1942-47), Briergate (1926-29), Northbrook
  (1931-36) and Lake Avenue, Glenview (1926); and a crossover beside each. Employee Time Table
  No. 58 counts about twenty passing or storage tracks on the whole railroad. Modelled: each as
  a third track 420 m long beside the southbound main (tools/build_route.py, PASSING), with a
  crossover between the two mains beyond each end (tools/build_branches.py). ASSUMED: the side,
  the length, two crossovers rather than one, and the place only to within a mile: each is on
  the nearest stretch to the place named where a third track overlaps nothing (no station,
  crossing, bridge, road, building or other railway's track in its strip:
  tools/place_passing_tracks.py found the stretches once and they are fixed in PASSING), and
  each crossover on the nearest clear 70 m within a quarter mile of its end.
- **A train the player is overtaking** (src/nsl.cpp) stops calling ten minutes before it would be
  caught, runs on to the next passing track ahead (southbound straight in; northbound over the
  crossover, along the southbound main and in), stands there until the player's train has gone
  by, and takes up its timetable again from that place, late. With no passing track before the
  end of its run it runs ahead to its terminus. This is how an inferior train cleared for a
  superior one under the standard rules; no North Shore document describing an overtaking was
  found.
- **The player in an inferior train** (a train of coaches; the Electroliner is never the inferior
  one) with a better train gaining from behind is given an order on the display: take the passing
  track so many miles ahead and wait. The switches are set for it: the train goes into the
  passing track of itself, and a signal at the leaving end stands at stop until the other train
  has gone by. ASSUMED: the order's form (the railroad used train orders and the dispatcher's
  telephone) and the leaving signal.
- **Block signals** are drawn for both tracks now, each on the right of its own track facing the
  trains that come to it, lamps showing only from in front (CERA's maps number them in pairs at
  a place). The other track's signals answer to the computer's trains on that track.
- **Street bridges over the line** stay level over every track under them (the C&NW's beside
  ours at Deerfield Road, 32.0 mi), not only over our own two, before coming down to the ground.
- **Lit tops of the Loop's towers** come on when it is properly dark, not at the first of dusk.
- **Rapid-transit lines built since 1950** that today's map does not date are left out of the side
  tracks by name: the Dan Ryan line and its connections, the Midway line, the O'Hare extension,
  the Congress (Forest Park) line. NOT DRAWN, because they are gone from today's map: the
  Metropolitan main line west of Tower 8 and the Wells Street terminal, the Kenwood and Stock
  Yards branches at 40th and Indiana, the North Water Street and Congress stubs, and the express
  pair between Chicago Avenue and Armitage. The Lake Street, Ravenswood and Evanston branches are
  drawn only for the first mile or so from our line.
- **73.83 mi, State Highway 31.** A long skew level crossing in the model. The elevation data shows
  no bridge approaches (the road and the ground beside it are level through the crossing);
  whether the highway was carried over the line in 1950 is NOT KNOWN.

## Milwaukee terminal: changing ends (0.1.77)

CERA Bulletin 107's map 27 shows the end of the line: the two tracks come north over the 6th
Street viaduct (the viaduct of 1908, which carried the street and both tracks in its paving, so
the bridge drawn there belongs in 1950; its real structure is still not drawn), pass the
"Express Station Crossover" (put in 1910, gone before 1963) between the Milwaukee Road's tracks
and St Paul Avenue, curve at Clybourn Street and fan into five stub tracks east of 6th Street,
tracks 1 to 4 at platforms and track 5 for coach storage, with a crossover between two of the
terminal tracks (taken out in 1951) and the team tracks of the Lower Yard to the east.

Drawn of this: the two main tracks to the bumpers, and now a crossover between them on the north
end of the viaduct (4,030 to 4,100 m beyond Harrison Avenue), its rails in the paving. A train
that changes ends at the terminal goes back down the track it came up and crosses there to the
southbound track, instead of being moved sideways onto it (`route_turned`, `route_terminal_xo`).

ASSUMED: that the Express Station Crossover was still in place in 1950 (the map gives no date
for its removal), its exact place and length, and which way it lay. Not drawn: the fan of five
stub tracks, the terminal's own crossover, the Lower Yard. Trains run by the computer still end
and begin their runs on the two main tracks.

## Elevated lines since taken down (0.1.78)

Where each ran, what stood in June 1950 and what used it is written up in `docs/OLD_L_1950.md`
(research, with sources and how sure each coordinate is). Drawn so far, by `tools/old_l.py` from
`data/old_l_1950.json`, called by `tools/build_branches.py`:

- **Metropolitan main line** (Garfield Park, Douglas Park and Logan Square trains, in use until
  1955-58). Two tracks west from Tower 8 (Wells and Van Buren) over Van Buren Street, north half a
  block over Market Street (today's Wacker Drive) on an S-bend of 29 m radius, and west as four
  tracks in the middle of the block between Jackson and Van Buren (41.8775), over the river, to
  -87.6452, where the model's reach ends just short of the reverse curve at Halsted Street. The
  north pair runs on east as two stub tracks to the Wells Street Terminal's place (-87.6342).
- **Tower 8.** The Metropolitan ran right-handed: the south connector track is the inbound one and
  runs straight into the Outer track of Van Buren Street; the north one runs straight into the
  Inner track. Inbound trains cross from the south track to the north by a crossover just west of
  the junction and so reach the Inner track; outbound trains leave the Inner track on Wells by a
  curve to the west across the Outer track, on to the north connector track. Every track of the
  old line starts at a point of the track it joined and runs on along that track's own line, so
  nothing had to be moved to fit.
- **Congress stub** (the North Shore's baggage station in 1950): one track straight on up Holden
  Court from the Harrison curve, off the southbound track at 8,345 m, 206 m to a bumping post at
  Congress Street.
- **Service:** the Metropolitan trains run by the computer now come in from the west end of the
  drawn line, go round the Inner Loop and leave by it (5.1 km, ten calls), instead of a circuit
  from Wells and Van Buren. A strip of buildings is kept along the line as along Lake Street.

ASSUMED or simplified: the main line's latitude (+/- 15 m); the S-bend's radius and Market
Street's place (-87.6365); one crossover where there was a scissors; the outbound curve's radius
(23.8 m, set by where it leaves a point of the Inner track); the river crossing drawn as plain
girder spans, not the two Scherzer rolling-lift bridges; the terminal as two stubs, not four,
with no head house, platforms or Chicago Aurora & Elgin trains; no stations (Franklin, Canal) on
the old line; the Congress stub's platform, station house and the crossover south of its switch
not drawn. West of the river few buildings stand along the line: today's map has little there
and the 1938 blocks have not been rebuilt.

Not yet drawn: the North Water stub (it stood, unused, until 1963; its turnout lies where the
model's Merchandise Mart platform begins, the model's station being about 40 m too far south),
the Kenwood and Stock Yards branches (both ran as shuttles from Indiana Avenue in 1950; the
side-track builder does not yet reach south of 16th Street).

## Old 'L' lines, second part (0.1.79)

The research in `docs/OLD_L_1950.md` is now complete; its main source is the Sanborn atlas of
Chicago corrected to April 1950, which draws the 'L' tracks to scale.

- **North Water stub** drawn: a double-track turnout to the east off both main tracks on Wells
  Street at 10,580 m (28.8 and 32.8 m radius; the southbound track's curve crosses the northbound
  track), then two tracks over Carroll Avenue (41.8885) for 244 m to bumping posts at -87.6313,
  above the North Western's track in the street. No trains use it: it had had none since 31 July
  1949. Its platforms and North Water Tower are not drawn. The atlas puts the turnout 15-20 m
  north of where it is drawn (+/- 10 m).
- **Merchandise Mart station** moved 80 m north, to 10,705 m: it stood across the stub's
  turnout. The atlas has the platforms ending at a footbridge just north of where the stub turns
  off.
- **Metropolitan main line** moved on to the atlas's course: level at 41.87757 from the junction
  to the river bank, on a skew over the river to 41.87748, south a little to 41.87732 at Canal
  Street, and back north between Clinton and Jefferson Streets to 41.87750. The Market Street leg
  is at -87.63672, over the model's Wacker Drive (the atlas gives -87.63704, which in the model
  is out over the river: today's bank).

Still to draw: the Kenwood and Stock Yards branches (courses are in the research); the Wells
Street Terminal's other two stubs, its platforms and the Chicago Aurora & Elgin's trains; the
stations on the old lines; the Market Street stub is not wanted (taken down in 1948).

## Old 'L' lines, third part: the Kenwood and Stock Yards shuttles (0.1.80)

Both branches left the South Side main line at Indiana Avenue, where it runs east and west along
40th Street, and both were worked as shuttles from pocket tracks there in 1950
(`docs/OLD_L_1950.md`, sections 2 and 3).

- **Kenwood:** a pocket track 3.9 m north of our northbound track from 2,200 m, straight on east
  where our tracks turn south, then the branch's north track along the course traced in the
  research; the south track leaves it 110 m out. Drawn for 1.7 km, to the edge of the model
  near Lake Park Avenue.
- **Stock Yards:** a pocket track 3.9 m south of our southbound track from 2,325 m, straight on
  west where our tracks turn north, then along the line of 40th Street to about Union Avenue
  (1.7 km), where the model ends; the turn south into the yards and the loop are beyond it.
- **Trains:** one two-car train on each, running in along the branch, standing 45 s in the pocket
  while the motorman changes ends, and out again (`turn` in a course, `src/cta.h`; the cars stay
  where they stand and the course leads back out over the same rails).
- Ground heights for the side-track builder now reach south of 16th Street (`dem_south5`), so
  about 6 km of railroad track that the map extracts already held between 16th and 18th Streets
  is drawn as well.

ASSUMED or simplified: both branches at the main line's rail level throughout, on steel where
that is more than 2.5 m above today's ground and otherwise on the ground as it now is (the
Kenwood's embankment survives and is in the elevation data; its concrete walls, street bridges
and the freight track beside it are not drawn); the pocket tracks' places beside the platforms;
no connection from either pocket to the main line; no stations on the branches (there is no
Indiana station in the model either); one train per shuttle and how often it runs.

## Old 'L' lines: connections (0.1.81)

Nothing is extended beyond the model's existing limits: the Metropolitan, Kenwood and Stock
Yards lines still end where the model does. Added inside it, so that no piece of track stands
unattached (`tools/old_l.py`):

- **Indiana Avenue:** each shuttle's pocket track is joined to the main-line track beside it by
  a crossover beyond the pocket (Kenwood's to our northbound track, the Stock Yards' to our
  southbound). The Kenwood pocket starts 50 m further west (2,250 m) to leave a train's length
  clear of the crossover.
- **Wells Street Terminal:** four stub tracks, as it had (two more leave the north track east of
  Market Street, one after the other), and a crossover west of the river joining the terminal's
  tracks to the pair that runs to the Loop.
- **Congress stub:** the crossover between our two tracks just south of its switch, by which a
  northbound train reached it.
- **North Water stub:** a crossover between its two tracks ahead of the station.

ASSUMED: each crossover's exact place, length and hand, and one crossover where the Congress
junction and the terminal's throat had more. Still not drawn: stations and platforms on the old
lines; the Kenwood embankment's walls and street bridges.

## Old 'L' lines: stations and the Kenwood embankment (0.1.82)

- **Platforms** (`OLD_PLATS`, `src/gen/old_stations.cpp`, drawn by `build_old_platforms` in
  `src/world.cpp`): a wooden deck at car-floor height, a railing along the side away from the
  track, a peaked canopy on posts, posts and a stair down to the street. Franklin and Van Buren
  (a side platform outside each track); Canal (an island platform in each pair, the outer track
  of each pair standing 3.4 m off for it); Wells Street Terminal (a platform along each outer
  track and a concourse across the ends); Indiana Avenue (a platform each side of our line, each
  running round the far side of its pocket track); South Park, Vincennes and Cottage Grove on
  the Kenwood branch (island platforms, the south track standing off); Wallace on the Stock
  Yards branch; the Congress stub's platform; the North Water stub's two.
- **Trains call** wherever a course passes one of these stations (`build/old_l.json`,
  `tools/build_cta_paths.py`): Metropolitan trains at Canal and at Franklin and Van Buren both
  ways, the Kenwood shuttle at its three stations, the Stock Yards shuttle at Wallace.
- **Kenwood embankment** (Prairie Avenue to Lake Park Avenue): drawn as fill between concrete
  walls with a parapet (side-track flag 2048), on ground taken down to street level 6.2 m below
  the rails, with a girder span at each of the eight streets the map marks as bridged and an
  abutment face at each end of each span. West and east of it the branch is on steel.

ASSUMED or simplified: every platform's length, width and form (generic; none is the real
station building); two side platforms at the terminal where it had two islands and one side
platform; side platforms at North Water where it had three; the Indiana platforms' exact
places; the embankment's height and the walls' form; no freight track beside the Kenwood's
two; Ellis-Lake Park station, at the very edge of the model, is left out. The player's train
cannot run on these lines, so these stations are for the trains the computer runs.

## Evanston services run by the computer (0.1.83)

The Evanston line is drawn from Howard to about Main Street, Evanston (the model's limit), and
its two tracks do join ours at Howard. Two services now use it (`tools/build_cta_paths.py`):

- **Evanston Express**, rush hours only (mornings Monday to Saturday 6 to 9, afternoons Monday
  to Friday 3:30 to 6:30, Saturdays to 5:50; `when` in a course, `rush_hours` in `src/cta.cpp`):
  in from the north edge on the southbound Evanston track, down track 1, round the Outer Loop
  and back up track 4, and out at the north edge; 39 km. It calls at Howard, Morse, Loyola,
  Wilson (northbound), Chicago, Merchandise Mart and the Loop stations.
- **Evanston shuttle**, at all other times: one two-car train from the north edge to Howard,
  where it reverses on one of the middle tracks, and back.

A fault found on the way: the course builder took a side track by where its first point lay and
so left out the Evanston's southbound track (it begins north of 42.03); courses over the Evanston
line would have used one track both ways.

ASSUMED: how often each runs (the Express at 2.2 times the North-South interval, about every
6 or 7 minutes at the peak; no 1950 timetable has been found). Simplified: the Express calls at
Morse, Loyola and Wilson in whichever direction its course passes their platforms, not by the
morning and evening rule of 1950; its cars are the same 4000s as every other train's. The
computer's Express trains share tracks 1 and 4 with the North Shore's trains run by the
timetable, and the two kinds do not yet keep clear of each other.

## Four tracks Chicago Avenue to Armitage; the South Side centre track (0.1.84)

- **Outer pair, Chicago Avenue to Armitage.** Tracks 1 and 4 are drawn 3.9 m outside our two
  tracks from 150 m north of Chicago Avenue station to the portal south of Armitage, on the same
  steel structure and at our rail height, running onto our tracks over 60 m at each end.
  Sedgwick's platforms are moved out to the outer tracks. The Ravenswood trains run on the outer
  pair and still call at Sedgwick. ASSUMED: North Shore trains and the Evanston Express use the
  inner pair; the places of the switches at each end.
- **South Side centre track.** A third track lies between our two from 43rd Street to 18th
  Street, and again from 14th Street through Roosevelt Road station, on our deck (no supports of
  its own), eased onto our northbound track over 45 m at each end. No train is scheduled on it.
  The gap from 18th to 14th Street is where the subway incline stood; the incline itself is not
  drawn yet, so North-South trains still do not run south of it.
- Parameters are in `data/old_l_1950.json` (`outer_pair`, `centre_track`); the tracks are laid
  by `extra_tracks()` in `tools/old_l.py`.
- Tested: quick tests 241,025 checks, none failed; Roosevelt Road to Belmont driven both ways,
  98,983 checks, none failed; trains run for 25 minutes at 8, 13 and 17.5 h, nearest approach of
  any two cars 3.2 m.

## The subway incline, North-South trains on the South Side, and a review of the CTA courses (0.1.85)

- **13th Street incline (1943).** Two tracks come up between ours from the subway portal at 13th
  Street to the junction at 17th Street: the east one runs on as the South Side's centre track
  and is reached from our northbound track by a switch; the west one runs on as the southbound
  track. The southbound 'L' track from Roosevelt Road swings out to 11.2 m from ours round the
  incline, as today's map still has it (`tools/build_route.py`). Positions from today's map;
  grades (3.2 % then 2.2 %) ASSUMED. Steel structure down to the ground, then an earth cutting
  (the ground's own points are too far apart for a walled cut), a headwall with two openings, and
  240 m of track under the ground beyond it that is not drawn (flag 8192) where trains come on and
  go off. Each of our two tracks stands on bents of its own where the incline passes between
  (`SPLIT_BENTS`). Streets are stopped short at the incline (15th Street, for one): ASSUMED.
  Today's map tracks of the junction (the Orange Line's of 1993) are left out.
- **North-South trains, South Side.** Two courses: out of the portal, up the incline, south on the
  southbound track to the edge of the drawn line; and north on our track, over the switch at 17th
  Street and down into the portal. Stations open in June 1950: Cermak, 33rd, 35th, Indiana, 43rd,
  47th (18th, 26th, 29th, 31st and Pershing closed 1 August 1949), side platforms, lengths
  ASSUMED. They are not tied to the North-South trains north of the Armitage portal: each end
  keeps its own interval.
- **Wells Street Terminal.** In rush hours one train at a time runs in on the terminal's south
  track to the bumping post and out again. As drawn that track has no switch to the others.
- **Review of every course against the tracks as drawn** (`tools/build_cta_paths.py`):
  Ravenswood: southbound track from Belmont, outer pair Armitage to Chicago Avenue, Outer Loop,
  back by our track and the outer pair. Evanston Express: outer tracks from Howard, inner pair
  Armitage to Chicago Avenue, Outer Loop; it now calls at Wilson southbound (the southbound track
  there stands 25 m from ours and was not being taken for part of our line). Lake Street and
  Metropolitan: Inner Loop. Kenwood, Stock Yards: shuttles from their pockets at Indiana.
  Evanston shuttle: turns at Howard. All run together at 8, 13, 17.5 and 22 h with no two cars
  nearer than 3.2 m (trains on tracks side by side).
- **Left as they are, by the owner's choice:** the driven Evanston Express still ends at Howard
  (taking the player's train off our own line is a large change); the South Side centre track,
  the North Water and Congress stubs and Roosevelt Road's centre track carry no trains.
- Tested: quick tests 241,025 checks, none failed; Roosevelt Road to Chicago Avenue driven both
  ways, 44,625 checks, none failed.

## Roosevelt Road: the train is turned on the centre track; one structure for the four tracks (0.1.86)

- **Roosevelt Road.** Side platforms, with the centre track between the two running tracks (as the
  notes have it; a platform between the tracks had been drawn, and the centre track ran through
  it). South of the platforms a switch leads from the southbound track into the centre track and
  another from it to our northbound track (`ROOSEVELT_POCKET`; their places ASSUMED).
- **Turning the train.** When the motorman of a North Shore train at the end of its run south
  changes ends (X), the computer takes the train: south over the switch into the centre track,
  six seconds for the walk through the train, the other cab, then north over the other switch to
  the northbound platform, where it is the player's again (`turn_step` in `src/sim.cpp`; a line
  on the screen says what is happening). It waits in the centre track while a computer-run North
  Shore train stands at the northbound platform. Computer-run trains themselves still end and
  begin at the platforms. Tested in the quick tests (`test_roosevelt_turn`): no car steps
  sideways at any moment, and the train ends at a stand on our track at the platform.
- **Four tracks, Chicago Avenue to Armitage.** The outer pair no longer stands on bents of its
  own beside ours: the structure's bents, walks and railings are widened to carry all four
  (`outer_w` in `src/world.cpp`).
- **Pole line on the steel structure.** A pole stands on the outside girder at the structure's
  edge where it is; it had hung beside the structure wherever the tracks were closer together
  than within 120 m either way, and between the southbound and the outer track.

## Spots from play, 16 December (0.1.87)

- **Bridge abutments flickering (13.61 mi, 36.54 mi and every other bridge).** The strip of
  cinders from where the ground steps down out to the abutment's wall was drawn twice on one
  plane, back to back, a centimetre under the coping's top. Drawn once now, facing up, 7 cm down.
- **A bridge of ours over nothing (18.36 mi).** A bridge over a street is evidence of the street.
  A side street passing under one is kept whatever the pruning of later streets says, and where
  today's map has no street through such a bridge the nearest street running up to it (within
  110 m, in line) is carried through and 45 m beyond (`tools/build_scene.py`). Two bridges gained
  a street; six more stand over no street the map knows of (rivers, railways or paths).
- **Switches.** A length of track ending on another between two of its points (they stand 7.6 m
  apart) is now curved in along it like one ending on a point: 1,022 lengths reshaped, from 776.
  And where today's map draws a siding and the stub beyond its switch as one bent line with the
  lead butting into the bend, the lead and the half it is in line with are made the through
  track and the other half curves off it: 22 places. The yard leads at 19.3 mi (the Skokie
  shops) are otherwise as the map draws them, tracks crossing one another included.
- **Road vehicles on the tracks.** A vehicle standing on a crossing moves off it whatever the
  signal, stop sign or queue ahead says: it closes right up to the vehicle in front, which is
  made to move on in its turn (`shove` in `src/traffic.cpp`).
- **Changing ends** anywhere now takes six seconds at a stand (the walk through the train) before
  the other cab is the player's; the screen says so. At Milwaukee, as before, the train then goes
  back down the track it came up to the crossover on the viaduct.
- **46.15 mi (checked, not changed).** The Waukegan River crosses the line at 46.09 mi; today's
  map has it in a culvert there, and the rails stand 0.5 to 0.9 m above the ground about them, so
  there was no room for a bridge. What carried the stream in 1950 has not been found.
- Tested: quick tests 241,033 checks, none failed. Howard to Dempster driven both ways: 82,704
  checks, 32 failed, all "rails only 2.5 to 3.0 m over the ground under the bridge" at Howard
  Street, and the same 32 on the version before this one (the older fault noted for the
  bridges from Wilson to Howard).

## Shop interiors; lamps at dusk; evening CTA trains; more spots (0.1.88)

- **Shop interiors** (`src/buildings.cpp`). A store within 110 m of the track (1,255 of them) has
  the wall that most faces the track opened: its ground-floor windows are glass, and behind them
  are its shops, each one to three windows wide and 4 m to four fifths of the building deep,
  furnished from plain boxes as one of six trades (grocery, diner, clothing, drug or hardware,
  barber, tavern; which, by chance). Nothing is swapped with distance: far off, a room is a few
  dark pixels behind its glass. Everything in a room carries the room's lamp, so it lights at
  dusk; diners and taverns stay lit all night, about half the shops go dark in the small hours.
  All generic: no shop is a real one.
- **Lamps** begin to come on with the sun nine degrees up (it was six), and shop windows are the
  first of them.
- **Evening CTA trains** every six minutes from 7:30 p.m. to midnight (it was eight, and at 8 p.m.
  the lines looked empty). ASSUMED like the other intervals: no 1950 timetable has been found.
- **Ties under crossovers between our own tracks.** A crossover's or turnout's ties were left out
  wherever one of our own tracks lay beside it, as under a senior side track's long timbers; but
  our tracks' ties are plain, so on the steel 'L' the crossover's rails lay on bare deck (12.46
  mi). Its timbers now fill from one track's tie ends to the next's.
- **Speed boards** no longer stand on a station's platform: one that would is set before the
  platform's near end.

## CTA trains keep the posted limits; a turnout's rails begin at the track's own (0.1.89)

- **Speed limits for the computer-run CTA trains.** They slowed for curves and for one another
  and never passed 38 mph, but took no notice of the posted limits the player's train is held to.
  Now wherever a course runs on one of our tracks, and on the North-South's own run, the limit
  for 'L' cars at that place applies (15 mph round the Loop, 45 beyond: `ZONES` in `src/sim.cpp`),
  and a train brakes for a lower limit ahead. On track of their own (Lake Street, the
  Metropolitan, the branches) only the curves limit them: no figures are to hand for those lines.
- **Turnouts off our own tracks.** The first pieces of a turnout lie on the track it leaves and
  were left out whole (a second bed on the same ground), so its rails began two or three rail
  lengths along, square-ended, a hand's breadth from the main rails (19.26 mi, the lead to the
  Skokie shops). Their rails are drawn now: a turnout's rails begin at the track's own rails and
  draw away from them.

## Shops on the street sides only, and round the corner (0.1.90)

- A store has its shop windows on the walls that face a street or a parking lot (a street's line,
  or a lot's middle lines, passing 3 to 30 m out from the wall: `faces_street` in `src/world.cpp`)
  and plain wall in its own colour at that height on the others: a party wall, the back on the
  alley. One that faces no street the map knows of is given a front toward the track.
- Every such wall of a store within 230 m of the track (it was the one wall most facing the
  track, within 110 m) shows its shops. The wall most facing the track is laid out first; rooms
  on the other walls are made as deep as those already there allow, and where a window opens on
  a room that is there already it is simply glazed, so the shop on a corner is one room seen from
  both streets. One shop in eight is shut: dark panes that never light.

## The Milwaukee terminal's platforms count as a street (0.1.91)

- For a store's shop windows the track's line counts as a street from Harrison Avenue to the end
  of the line: along the streets the track lies in, and past their end beside the terminal's
  platforms, which a commercial building next to them fronts on. (The building beside the
  platform had plain wall there.)

## Four of the line's own tracks from Chicago Avenue; more spots from play (0.1.92)

- **Chicago Avenue to Armitage.** The outer pair added in 0.1.84 was side track beside ours, drawn
  by other code than the line's own (no third rail, another deck) and pinched to two tracks short
  of the subway portal. It is gone: `tools/build_route.py` now carries the route's own middle pair
  south from the portal to just north of Chicago Avenue station (first switch about s = 11,690),
  so the four tracks are one structure, drawn as north of Armitage. Ravenswood trains keep the
  outer pair, the Evanston Express the inner one. `ROUTE_SUBWAY_PORTAL` says where the
  North-South trains come up.
- **The Loop at one level.** Today's map has the tracks on Wells and Van Buren about a metre below
  the height the route gives its southbound line there; a train on one stood clear of the other's
  rails. Steel track within 70 m of that line now takes its height (602 points).
  `CTAHEIGHT=1 build/shot` lists each course's height against the track as drawn (worst 0.52 m).
- **32.0 mi, Briergate.** A station named for a road that bridges the track stands under that
  bridge, as the stations in the cut do, not 45 m along from it.
- **42.76 mi.** Today's map has a 320 m spur curving across both of our tracks at North Chicago
  Junction, ending at nothing either way; it was drawn on its own girder span over dug-out
  ground. A track under 500 m long that crosses our line at rail height north of Howard, reaching
  10 m to both sides, and joins no other track at either end, is left out as laid across the
  roadbed since (1 piece). (0.1.92 and 0.1.93 also dropped the piece of the Chicago & North
  Western that crosses us at South Upton, a real crossing of 1950 under the interlocking there:
  it runs on into the C&NW's own tracks both ways, and is kept from 0.1.94.)
- **54.94 mi, State Line.** The platform stands on the embankment 75 m north of Russell Road with
  nothing between. A station whose nearest road passes 28 to 450 m off gets a cinder path from
  the platform along the foot of the bank to that road (34 stations).
- **Road vehicles' wheels** have a tread's width, an inner face and a hub cap; they were discs.

## Sound (0.1.93)

Nothing is recorded: `web/sound.js` synthesizes everything in the browser, tones as FM voices (a
sine carrier whose frequency a second sine swings) and the rest as filtered noise. The simulator
plays nothing; `src/sound.cpp` reports each frame what there is to hear (`SND_*` in `src/sim.h`,
read by the page through `el_sound`): the driven train's speed, power, brake, horn and bell, what
it runs on, and the sixteen nearest other sources with distance, side and Doppler factor.

- **The driven train.** Gear whine at the gears' mesh frequency (21.7 Hz per m/s: 36 in wheels,
  about 62 teeth, ASSUMED), so its pitch is the speed; its loudness and edge are the power taken.
  A lower motor hum under power; a rumble that rises with speed, with a hollow roar added on a
  bridge or the steel 'L' structure; wind at speed; the wheels of the nearest car over the joints
  of 39 ft rail (axle, axle ... axle, axle); air let in and out of the brake cylinders, shoes
  grinding, and the squeal of the last few miles an hour; flange squeal on curves under 220 m
  radius; the air compressor now and then. Heard from outside the train it fades with distance.
- **Horn, whistle and bell.** `H` held blows the Electroliner's two-note air horn, or a steel
  coach's or an 'L' car's air whistle; `G` starts and stops the bell (none on a CTA train).
  ASSUMED throughout: which trains carried what, and every pitch; no recording was measured.
- **Other trains** are heard rolling, by their own speed. A computer-run North Shore train
  whistles for a grade crossing (two longs, a short and a long, the last held onto the crossing)
  and keeps its bell going in Milwaukee's streets. CTA trains meet no crossings and do neither.
- **Crossing bells** ring while a crossing's signals are working; **police cars and fire
  engines** out with their lamps flashing sound a wound siren (the fire engine's deeper, with its
  bell).
- **Doppler.** The simulator remembers each source's distance from the ear from frame to frame;
  the rate it closes or opens gives the factor c / (c + rate) every pitch of that source is
  multiplied by (a crossing bell passed at 22 m/s: up 6.9%, then down 6.0%).
- From 0.1.95 the gear whine is much quieter inside the car (it was the loudest thing there and
  shrill at speed): under half the level, through a low-pass at 520 Hz, and thinned as its pitch
  climbs; the low motor hum carries the sense of power instead.
- From 0.1.96 the rolling noise (the hiss of wheels on rail, and the roar on steel) is about a
  third of what it was and duller; wind and brake grind are down too.
- From 0.1.97, inside the car the rolling noise is a low murmur (a ninth of the first version),
  with wind, hum and whine down again; other trains are as they were in 0.1.93 to 0.1.95.
- From 0.1.98 the clack of the rail joints is about three times as loud, with a ring to it.
- From 0.2.0 nothing high and steady is left while running: the tick of noise on each rail joint
  (a dozen a second ran together into a hiss) and the wind are gone, the rolling noise is cut off
  lower, and flange squeal is lower, quieter and only at a crawl on a sharp curve.
- Inside a car what is outside is heard muffled. `Q` turns sound off and on (remembered).
  A browser lets sound begin only after a key or a click.
- Checked: each voice played in a headless browser and its level and strongest pitch measured
  (motors 441 Hz at 20 m/s, 770 Hz at 35 m/s, 2.4 times as loud under full power as coasting);
  `tests/test_main.cpp` checks the report itself. Not heard by ear by anyone yet.

## Spots from play, 16 December, evening (0.1.93)

- **Signal at the end of a passing track.** It showed stop only for the player's train ordered
  in. It now shows stop too while a computer-run train stands in that passing track waiting for
  the player's to go by.
- **Houses outside Cook County were all brick.** The wall material came from the Cook County
  assessor's record; with none (Lake County, Wisconsin) it fell to brick. A house with no record
  is now given wood four times in five, stucco 8%, brick 12% (the proportions recalled from the
  1940 Census of Housing for these states outside Chicago: NOT CHECKED against the tables), and
  white is the commonest paint (four of the nine frame colours).
- **Distant buildings had no windows** (9.33 mi, looking east from the 'L'): beyond 230 m from
  the track a wall had one to three panes for the night's lamps. A wall turned toward the track
  now has its rows of panes, where a near building's windows stand, at two triangles each.

## The full test and the crossing gates (0.2.0)

- The full test (`make test`), not run for many versions, reported 3,421 checks of vehicles
  driving through lowered gates and 232 of a vehicle on a crossing under the train. They were
  the test's own: it counted every traffic slot, and a slot with no vehicle out at that hour
  rides along its street unseen at full speed. The checks now look only at vehicles that are out.
  With that corrected the first 12 km of crossings give none on a crossing under the train and
  79 checks (a few vehicles) still moving within 9 m of a crossing as its gates come fully down:
  NOT YET LOOKED INTO.
- Two things tightened on the way: a street is tied to a crossing by the distance to its line,
  not to its mapped points (one with points 30 m apart could cross with none in reach); and
  clearing one crossing (0.1.87) never overrides the gates of another or a train on it.
- The full test's long drive stops after 1,400 s of running, which the line outgrew long ago (it
  reaches about 31 mi): its checks of the arrival at Milwaukee and of the run back have failed
  since. NOT FIXED here; the segment drives (`make segment`) cover the line piece by piece.

## Lit shops are rooms, not lamps (0.2.0)

- A lit vertex glows warm white whatever its colour (gfx.h), which is right for a lamp or a
  window pane and wrong for the inside of a shop: every wall, the back wall most of all, shone
  like a lit panel, and at night the shops were far too bright. A vertex whose normal has length
  2 is now a surface that a lamp lights: once its lamp is on it shows its own colour in warm
  lamplight (colour times 1.25 plus 0.10, tinted 1.0, 0.86, 0.62): about three-quarters as
  bright as a shop was, with dark things left dark. A shop's walls, floor, ceiling and
  furniture are such surfaces; bowls on the ceiling are its lamps. Both renderers.

## The Shore Line and the Mundelein branch (0.2.1)

Research and sources: `docs/NSL_BRANCHES_1950.md` (the timetable of 5 June 1949, the 1946 air
photograph of Lake County, CERA Bulletin 107's track maps). Data: `data/nsl_branches_1950.json`.
Generator: `tools/nsl_branches.py`, called by `tools/build_branches.py`.

- **Why they were missing.** Today's map has the old roadbeds as abandoned railway of the CNS&M,
  but mostly as the bike paths on them, and the track builder skips anything tagged a highway.
  The centre lines are now taken from those ways (named in the data file), eased where a path
  wanders, and two tracks laid 3.96 m apart either side.
- **What is laid, inside 1,480 m of our line:**
  the Shore Line Route from where it comes into the strip south of Lake Bluff, east of the
  Chicago & North Western, to North Chicago Junction; the East Line on to the Tenth Street
  terminal; the Libertyville-Mundelein branch from Green Bay Junction west past Knollwood to the
  edge; the north leg of the wye from South Upton Junction; and the branch's single track from
  Green Bay Junction beside our main (a third track for 690 m), under the C&NW, past the shuttle
  platform and down the west side of the Shore Line to Lake Bluff Junction. 24.2 km of track.
- **Junctions.** Each line's tracks come onto ours (or one another's) track for the same way:
  a turnout on each and one crossing. North Chicago Junction: as drawn, our own line begins its
  sharp curve to the north-west a little south of where the map has the two routes part, so the
  junction is laid where our tracks still point the way the East Line runs (s = 68,540): the
  Shore Line comes onto ours just short of that, the East Line goes straight on. ASSUMED: this
  placing, about 130 m south of the true one.
- **Under the North Western.** At North Chicago Junction and at Lake Bluff the C&NW's tracks go
  over on a girder span (lifted 3.5 m on its bank at the junction, where today's ground would not
  give the height) and ours dip under, 4.9 m rail to rail, at no more than 3%.
- **Overhead.** One trolley wire over each track from bracket arms on wooden poles (flags 16384
  and 32768 of a side track). The wire is as it was; the form of the supports is ASSUMED, and the
  wye and the West Line side had catenary on steel bridges, not drawn. Our own right-hand poles
  stand clear of the third track.
- **Stations**, low side platforms (flag 32; 64 a station building): Lake Bluff, Arden Shore,
  Downey's (East), Main Gate, North Chicago Junction, 22nd Street, Second Avenue, 18th Street,
  14th Street, Tenth Street; Knollwood; the branch platform at Lake Bluff. Platform lengths from
  the air photograph; the buildings are a generic frame station.
- **Trains** (`src/branch.cpp`, courses and runs in `src/gen/nsl_courses.cpp`): 91 runs by the
  clock. Shore Line locals between the map's edge, the junction and Tenth Street (timed from
  their junction time in the timetable; two cars). Mundelein trains, which used to vanish at
  Deerpath, take over there from the main-line train, run up our line to South Upton, round the
  north leg and west past Knollwood to the edge (and back). The Lake Bluff - Mundelein car: six
  weekday trips; its returns are ASSUMED. A branch train waits for the player's train where
  their paths meet. Between stops a train gains speed at 0.55 m/s2, runs at up to 20 m/s and
  brakes at 0.7: Lake Bluff to the junction in 6 min 45 s (timetable 6 min).
- **Not done:** signals, gates and crossing protection on these lines; trolley poles raised on
  these trains; the passing and storage tracks at Downey's and Main Gate; Pettibone yard.
- The map's own single "East Line" and "Libertyville Branch" tracks are no longer drawn as well.
  (The 320 m "spur" at 42.76 mi left out in 0.1.92 was the map's copy of our own main line
  through the junction, not a modern spur.)

## Phones and tablets; windows; vehicles on slopes (0.2.1)

- **Touch.** On a device with a coarse pointer the key list gives way to a control pad of icons:
  Power and Brake large at the right thumb, the emergency brake beside them; horn and bell at the
  left, with camera, change ends, map, sound, restart and menu above. Each button sends its key.
  A finger on the picture turns the view (two taps: ahead again). A phone held upright has the
  whole page turned on its side, so the picture is always the wide way: the user turns the phone.
  Starting a run asks for full screen and a landscape lock where the browser allows.
  Checked in an emulated phone and tablet only, not on a device.
- **Lit windows** were all one brightness and a little too bright. A window pane (a lamp of a
  dark colour) is now 0.46 + 2.3 x red of what a bulb is, and each pane's shade varies: about
  three-quarters of the old brightness on average, one window in seven much dimmer.
- **Road vehicles** tilt to the slope of the street under them.

## The Electroliner's cab, and the joints (0.2.2)

- **Cab.** Rebuilt from photographs of the cabs of 801 and 802 (not committed): cream lining, the controller cabinet with
  its handle, the brake valve on its pedestal, the fan in its guard, the boxes and meter on the centre post, the gauge
  board and the black switch panel on the header over the windscreen, fuse boxes, the telephone's box, the red notice,
  seat and extinguisher. Lettering is left out. The interior model keeps the compartment in deep shade for the car's
  lamps; the cab model lays cream faces just inside those walls, lit by the day only, so the cab is still dark at night.
- **Dials.** The four dials work: amperes (ASSUMED scale: about 520 A at full power, falling above 17 m/s), miles an
  hour (0 to 130, a mark every 10), the duplex air gauge (main reservoir and brake pipe) and the brake cylinder
  (pressures ASSUMED, they follow the brake handle). The dials' faces are drawn with the car's lamps after dark.
- **Rail joints.** One knock for each 39 ft rail, as the joints come (it was four: two trucks of two axles), quieter,
  and half as loud again at full speed. A little of the rolling rumble is back inside the train (low-passed; no hiss).

## North Chicago Junction: the Shore Line under the Chicago & North Western (0.2.3)

- **What was wrong.** The Shore Line as laid here crosses the C&NW about 160 m south of the researched place of the
  underpass ("the tunnel"), because our own main line is drawn on a broader curve than the real one through the junction
  and the East Line leaves it where the headings match (s = 68,540). The C&NW was being raised only round the researched
  place, so where the tracks actually cross it stood about a metre above the Shore Line on a black span: neither a level
  crossing nor a bridge. (The Shore Line did pass under the C&NW here: CERA Bulletin 107, map 21.)
- **Now.** The crossing is taken where the tracks as laid meet. Within 260 m of it the C&NW keeps the level of its own
  bank from the elevation data (beside our line it is otherwise drawn at our rails' height), the Shore Line falls toward
  the bridge at up to 3% from the switch that takes it off our line, and the C&NW's bank is raised by what is still
  wanting (1.8 m here, none at Lake Bluff) to give 5.8 m from rail to rail. The span has through girders with a floor
  0.75 m deep, on a concrete abutment at each end that closes the bank's whole section; the trolley wire comes down to
  4.7 m under the steel (flag 65536 on the track's points), eased over ten pieces each way.
- **The hollow.** A North Shore track dipping under a railroad is dug level for up to 23 m either side (it was a trench
  with kerb walls), so the bank of the line above runs straight down to the track's shoulder. The span covers the C&NW's
  points within 12 m of our tracks, so that the bank either side of it meets the shoulder and does not lie on the track.
- **Map tracks left out.** Today's map draws the old roadbeds as abandoned railway: a run lying along one of the tracks
  laid here for more than 60 m is that track again and is left out or cut back, and at the junction the map's 'West
  Line' and 'North Shore Line' (our main line on its true, sharper curve, up to 30 m inside ours) are not drawn as a
  second track. (Put right in 0.2.5, below: the main line re-laid on its true curves.)
- **Branch wire.** It runs on over the switch to meet our own wire (it stopped where the switch began).
- **Cab.** The fan stands below the windscreen, not in the glass.
- **Poles.** No pole of our own line stands in a track: where a branch draws away through a pole's place (the wire
  supports either side, the pole line on the left) the pole is set farther out, beyond it, a metre at a time.
- **Branch overhead.** The double-track branches have the main line's kind of support: a wooden pole either side of the
  two tracks with two crossarms for feeders, a span wire between the pair and the two trolley wires hung from it (no
  messenger: plain trolley wire; the research's photographs show side poles with span wires on the Shore Line). ASSUMED:
  the feeders. A single track keeps a pole with a bracket arm.

## Railings and poles at switches on the 'L' (0.2.4)

- The plank walk and timber railing along the steel structure are left out wherever one of the other tracks comes within
  3 m of the railing's line (a switch drawing away, a junction). The test for this had not been made at all since the
  outer pair between Chicago Avenue and Armitage became tracks of the line itself (0.1.92), so every switch off the
  structure ran through a fence.
- A pole of the pole line that stands on the structure's girder is left out where a track leaves across its place, and
  the wires span on to the next pole.

## North Chicago Junction re-laid on its true curves (0.2.5)

- **The line.** `data/raw/north_chicago_junction.csv` holds the main line through the junction node by node (the map's
  abandoned 'West Line' and 'North Shore Line' ways and the path on the roadbed north of them). tools/build_route.py
  lays the route on it between 42.3150 and 42.3193 N, rounded over 22 m only and eased into the line over 150 m either
  side: a left curve past the station and a right curve back to due north at Valley Junction, each about 85-105 m radius
  as the map has them (the research's estimate from the 1946 air photograph was 110-150 m). Before, rounded over 80 m like
  the rest, they were one broad curve up to 28 m off. The line is 40 m longer from here north: the places in src/sim.cpp
  that are given in metres beyond Howard (speed restrictions from Edison Court on) are moved by that.
- **Speed.** 15 mph through the junction is the timetable's own figure; the restriction now covers the switches and both
  curves (41,710 to 42,110 m beyond Howard).
- **The junction.** The East Line's tracks leave ours at s = 68,676 (42.3164 N, where CERA's map 21 and the map have
  the junction), along our track and curving to their own mapped line 150 m on (a cubic from one heading to the other);
  the Shore Line's come on 12 m short of that, having crossed under the Chicago & North Western about 60 m south, within
  20 m of the researched place of the underpass. One unnamed abandoned way of the map, which runs the West Line straight
  into the East Line past the junction, is left out. The station's stopping place is on the curve (42.31725 N).
- **Sound.** A crossing's bell and a siren die away faster with distance (their loudness near by is as it was); the hollow
  rumble on a steel span is a little louder and a fifth of it is heard on ordinary track.
- **Station at the junction.** The main line's platforms stand on the curve north of the split (centre s = 68,790), clear of
  the East Line's turnout; the East Line's own platforms and the station building stand in the wedge between the two
  routes, where it is wide enough. tools/nsl_branches.py now moves any branch platform (and its building) along its own
  track until it is clear of every other track, or leaves the building out (10th Street's moved 30 m off a crossover).
- **Phones and tablets.** The menu is laid out as on a desktop, side by side, at not less than 1040 by 560 px and scaled
  to the screen (it used to stack under 900 px of width, which on a phone is always); taps and drags on its maps are
  worked out through the page's turn and scale; the whole run is chosen to begin with, so Start is live at once, and the
  Start button stays at the foot of the panel however short the screen. Tried in emulation only (an upright phone, a
  phone on its side, a tablet), not on a device.
- **Cab.** The fan stands 0.35 m back from the wall under the windscreen (it was half in it).

## Phones and tablets: the page's own chooser (0.2.6)

- The timetable list, From, To, the date and the time are chosen from a panel of the page's own on a phone or tablet,
  which turns with the page. The browser's own pickers for a list or a date open upright whichever way the page is
  turned, so on a phone held upright (where the page is turned on its side) they came up sideways to everything else.
- On a phone (shorter side under 600 px) the timetable card is not shown over the picture during a run; a tablet keeps it.
- Tried in emulation only, not on a device.
- **The rumble of the train (0.2.6).** A voice of its own in web/sound.js (`rumbleVoice`): noise below about 150-230 Hz
  (two low-pass stages, a lift near 85 Hz), its loudness wandering slowly as the running of a train does, heard on any
  track whenever the train moves and rising with speed; on a steel span it is louder and a hollow drumming is added
  (resonances near 70 and 140 Hz). Measured at 30 m/s inside the car: about 0.05 rms on ballast and 0.10 on a span,
  against 0.09 for the horn; nearly all of it below 400 Hz. Not listened to: set by these measurements.
- **Rumble at low speed and in the street (0.2.7).** The rumble fell away too fast with speed: at the 25 mph of
  Milwaukee's streets there was next to none. It is now half of full by 5 m/s, and the simulator says when the train is on
  rails laid in a paved street (SND_STREET), where it is a third louder and fuller. Measured inside the car at 25 mph:
  0.026 rms on ballast, 0.040 in the street, 0.047 on a steel span (0.044 at 30 m/s on ballast).
- **Rumble on every track (0.2.7).** Off the steel the rumble is the bridge's own, nearly as strong, without its ring: one
  broad dull band about 120 Hz in place of the span's two sharp resonances, and a body an octave up (about 200-400 Hz)
  that small loudspeakers can give (below 150 Hz they give little, which is why there was "no sound" off the bridges).
  Measured inside at 30 m/s: 0.090 rms on ballast (80-160 Hz -33 dB, 160-400 Hz -33, 400-1500 Hz -46, above -72) and
  0.11 on a steel span (-31, -32, -43, -55); at 25 mph 0.053 on ballast, 0.071 in the street, 0.066 on a span.
- **Sirens.** Fire engines on a call are half as common everywhere (one vehicle in 500). Out of town (streets with few
  buildings) half as many police cars have their sirens going; in town the police are as they were.

## CTA trains at junctions; the open-track rumble; rail lengths (0.2.8)

- **Junctions.** The pile-up at 10.99 mi (Clark Junction, north of Belmont), found with the listing tool at 5:30 p.m.
  (`CTAWHY=1 CTALIST=17.5,300,16300,5 build/shot ...`, which drives the player's train north through it and prints any
  train that stands a minute off a station): a northbound Ravenswood train crossing from the outside track came with
  its head onto the middle track and there stopped to give the road to a North-South train, which has the right of
  way over it. But that train was behind it on the same track, standing at Belmont, and could not come on for the
  Ravenswood's own train in its way. Each waited for the other for a minute and a half (the time after which a train
  goes regardless), with an Evanston Express and the player's train held behind. A train no longer waits for a
  North-South train that will find it on its own track ahead. In that drive the longest any train stood there fell
  from 106 s to none; the nearest approach of any two trains is unchanged at six times of day.
  Also: a train ahead of the player's train on the player's own track does not yield to it; a train that must wait at
  a junction waits 12 m short of the switch that takes it off its track when it can still stop there; and one held for
  the player's train goes after half a minute if that train is standing.
  (0.2.9) The Evanston shuttle ran through an Evanston Express standing near Howard (`CTALIST=9,900`: two cars 0.5 m
  apart). Cause: the shuttle turns back at Howard on the northbound Evanston track, running some 660 m against the
  traffic to get there (no turning place on the drawn track avoids it), and at 9 a.m. the last expresses of the rush
  are still out when the off-peak shuttle begins; the two meet head-on inside each other's sighting distance. Now a
  service of certain hours does not start while a train of a service of the other hours is within 5 km of its course
  (`spawn_path`), so the shuttle begins some minutes after the last express has gone, and the first express of the
  afternoon waits for the shuttle to finish. Nearest approach at 9:00, 9:12, 12:00, 15:54, 16:06 and 17:30: 3.1-3.4 m
  (trains standing one behind another), no cars meeting; the shuttle is out at noon and the express in the rush.
- **Rumble.** A quarter of the steel span's drumming is in the open-track rumble too, and its body reaches a little
  higher: the two sounds were close, the open track a little too plain.
- **Rail lengths.** The knock of the joints comes at the length of each rail: nearly all the standard 39 ft give or take
  a few inches, about one in twelve a shorter rail of 24 to 36 ft (closure rails at switches and crossings, short rails
  on curves). ASSUMED proportions. (American track also had its joints staggered, one rail's opposite the middle of the
  other's; that lighter knock between is not made.)
- **The leg of the wye at Lake Bluff.** It is our line's own tangent carried straight on where our line begins its curve
  to the east, so its tracks start as ours. They were nevertheless eased onto ours over 110 m, by which they followed
  our curve for some way and swung back (2 degrees each way): the branch that should run dead straight ahead had a
  wobble in it. Now straight from the points (every piece on one heading, 8.6 degrees).

## Rumble, again (0.2.9)

- **Open track.** A little of the rattle of the track and of the trucks over it: a band of noise about 300-800 Hz at a
  tenth of the rumble's level, wandering with it, and a fifth of the steel deck's noise. Nothing above 900 Hz (that was
  the hiss).
- **Steel spans.** Louder (the rumble's level on a span 2.7 against 1.75 off it; it was 2.2) and more of steel: a third,
  sharper resonance above the two of the drumming (185 Hz rising with speed), more of the rattle and of the deck's
  noise. The drumming and the deck noise now pass a 900 Hz low-pass: their resonators' skirts reached well up.
- **A fault put right.** In 0.2.8 the line setting the drumming had its second half inside a comment, so the drumming
  neither wandered in loudness nor rose in pitch with speed.
- Measured inside (rms): 30 m/s ballast 0.086, steel 0.142; 25 mph ballast 0.052, street 0.070, steel 0.090. Not
  listened to.
- **0.2.10: 0.2.9's additions taken out.** On the steel spans 0.2.9 was "terrible, like hiss" where 0.2.8 had been
  "almost perfect". The rattle band (300-800 Hz) and the third resonance are silent on any track, the span's level and
  the deck's noise are as in 0.2.8, and the span is louder only by its low drumming (1.3 times). Kept from 0.2.9: the
  900 Hz low-pass on the drumming and the deck noise, the drumming's wander and rise with speed (the 0.2.8 fault), and
  a fifth of the deck's noise off the steel. Measured inside at 30 m/s on a span, 0.2.8 / 0.2.9 / now, dB: 400-1500 Hz
  -43.3 / -35.3 / -42.6; above 1500 Hz -55.8 / -54.1 / -65.6; rms 0.103 / 0.142 / 0.102. LESSON: "more steely" is not
  more noise in the middle of the band; ask before adding a voice to a sound the owner has said is right.

## The joint, wheel by wheel (0.2.11)

- Each joint is struck by the two axles of the truck under the listener in turn: two knocks one wheelbase apart (2 m,
  ASSUMED: the Electroliner's truck wheelbase was not looked up), so 0.2 s apart at 20 mph and 0.055 s at 80. The second is
  a little lower and softer; loudness and pitch vary a little from joint to joint. Still one beat for each joint.
- NOT MADE: the neighbouring trucks (on the articulated Electroliner about 11 m apart, nearly a rail length, so they strike
  almost in step with the one underfoot), and the staggered joint in the other rail.
- The knock itself is still the synthesized one (a low knock at 82 Hz and a short ring at 410 Hz), not taken from a
  recording. No recording has been analysed.

## The Electroliner's picture on the start screen, and the motors (0.2.12)

- **Picture.** `web/train_electroliner.png` is a new render from close before the nose, low, in evening light:
  `ICONCAM="-4,-4,1.6,5,0,2.3,18.9,200" ./build/shot build/sw icon_electroliner` (the eye 4 m ahead of the nose and 4 m
  to the west, 1.6 m up, 6:54 p.m., 200 m north of the old place), cropped (130,95)-(1130,648) and reduced to 416 x 230.
  The other two pictures are as they were (daylight).
- **Motors.** Under power the hum is a third louder and the gears a fifth (asked: "a little louder"). Nothing else in
  the motor sound was changed. NOT MADE, and what this kind of equipment would add: the clack of the contactors under
  the floor as the control notches up through its resistance steps, and the line switch dropping out when power is
  shut off; the gears' note changing between power and coasting. 600 V DC series motors with resistance control have
  no electronic whine and no mains hum.
- **0.2.13: ordinary track nearer the street's rumble.** Of the three rumbles the span's and the paved street's were
  right and ballasted track's "too low": it now has 0.65 of the street's hardness (fuller in the 160-400 Hz body, a
  little louder, its filters a little higher). Spans and streets unchanged. Inside at 25 mph, 160-400 Hz: ballast -37.4
  dB (was -40.9), street -36.1.

## Motors, gears and contactors (0.2.14)

Asked: "do your best to make a realistic motor sound for this kind of motor... just avoid any hiss", and that every
train make what the driven one makes. `motorVoice` in `web/sound.js` (its comment has the reasoning):

- **Gears.** Three tones at the rate the gear teeth meet (21.7 Hz for each m/s), 1.2 per cent apart so that they beat
  slowly as the gears of several axles do, with harmonics by FM at ratio 1. Under load a growl rich in harmonics;
  coasting, a thin singing. Inside the car low-passed at 560 Hz and thinned as speed rises (the high note inside was
  disliked earlier); outside brighter and now clearly louder under power than coasting.
- **Notching.** Ten resistance steps from rest to full parallel (13 m/s Electroliner, 11.5 steel coaches, 9 'L' cars),
  one for each tenth of that speed, each a clack under the floor and a surge in the growl and hum that eases over 0.7 s;
  the lever's position limits them (off, 3, 5, all ten; with slack so a lever near a position does not chatter); the
  line switch closing and the change from series to parallel are heavier; power put on at speed runs the steps up at
  three a second; shut off, one heavier clunk.
- **Above full parallel** the gears' loaded note falls off gently with speed (as the 0.6 power).
- **The low hum** is as it was, following the steps' surges.
- **Other trains** have the same voice and the low rumble (they had one plain tone and a band of noise). What their
  motorman is doing is told from their speed: gaining, power on; losing, off; holding above 4 m/s, the series position.
- ASSUMED throughout: the number of steps, the speeds, the wheelbase; no recording was analysed; not listened to.
  NOT MADE: the motors' ventilating fans and the brushes on the commutators (both are noise: hiss), dynamic braking.
- Measured (old / new, rms): inside under power 3 m/s 0.052/0.045, 8 m/s 0.063/0.064, 15 m/s 0.078/0.081, 30 m/s
  0.108/0.108; above 1500 Hz never higher than before (inside -69 dB or below; a passing train -50.3 against -44.9).
  A passing train at 20 m is louder than it was (0.043 against 0.029), by the rumble and the hum it did not have.

## A dead band at the lever's off position (0.2.15)

Between power and brake the handle has a dead band of 0.12 of its travel each side of off (`LEVER_DEAD`): coming back
from power with the brake key held, the lever rests at off ("coasting") for about a third of a second before the brake
begins, and the same the other way. Keys and the touch pad alike (both move the same handle).

## Shops not all lit alike (0.2.16)

A shop's room had one of three brightnesses (diner 0.90, store 0.76, tavern 0.50 of its surfaces' colours by lamplight).
Now each has its own, from its seed: stores 0.56 to 0.86 (a drug store or a grocery 0.07 brighter, a barber's 0.04
dimmer, none above 0.92); of eating places four in ten are dim dining rooms (0.50-0.68) and the rest bright lunch
counters (0.80-0.92); taverns 0.36-0.58. The lamp bowls on the ceiling follow (0.55 + half the room's level).
Checked by a night render of the shops on Wabash Avenue under the 'L' (s = 9,385 and 9,470).

## Level crossings (0.2.17)

Asked: a crossing "rendered in a single piece without road sections being laid over the track", the road pieces joining
"at the edges of the crossing section at the level of the tracks", the road surface carried through "at the angle of the
road", "level with top of tracks, but tracks cut through road surface", no z-fighting or overlaps; power poles not in
the road; several roads crossing at one place allowed for. Two sets of pictures: streets running under the ballast
(residential streets, never raised to the rails) and streets standing as a slab over the rails (the gated crossings).

- **What a crossing is now** (`build_crossing`, `src/world.cpp`). Within 2.6 m of the centre line of any track the
  street, its verges and its walks are one surface exactly at the top of the rails, in the street's colour, bounded by
  the street's own edges (so at its angle) and by lines 2.6 m outside the outer tracks. It is cut open along every
  rail: a slot for the head (7 cm) which the rail itself fills flush, and a flangeway inside it (7 cm) whose floor
  shows dark 4.5 cm down. Nothing lies over or under anything at the same height. From the edge the roadway, verges and
  walks ease to their own grade over 16 m, with earth banks where they stand more than 0.22 m above the ground. The
  ordinary street begins where that ends. Ours, the route's other tracks and side tracks are all taken in, each at its
  own height (between two tracks the level runs from one to the other).
- **Which streets** (`crossings_scan`, run once at start). Every drawn street (primary to residential, not a bridge
  or tunnel) whose middle line crosses ours between Howard Street and the streets of Milwaukee, at more than 20 degrees
  to the line, away from the railway's bridges and the streets' bridges over it, and on the level: either one of the
  84 gated crossings, or the ground 22 m out each side within 2.2 m of the rails. A road that lies on the tracks' bed
  for more than 45 m is not one. ASSUMED: that the residential streets found this way (some 60) crossed in 1950; they
  come from today's map. They have a crossbuck each side and no gates, lights or bell; road traffic runs only on the
  through streets, so none crosses them.
- **Streets not on the level** and not crossings are no longer drawn where they lie on the tracks' bed (`on_trackbed`).
- **Several streets at one crossing** (five places: 43.2, 43.3, 64.6, 70.9 and 85.1 mi) give way to one another: the
  wider keeps its roadway and, at the rails, its whole width; the other stops at its edge; no walk or verge is laid
  across another street's roadway. At 64.6 and 85.1 mi a wide street crosses at about 22 degrees and so covers some
  60 m of track: that is the geometry, not a fault.
- **Heights of other streets** (`road_adjust`). A street is brought to the rails only where it lies on a crossing
  street's own line (the piece that carries it on, or one that joins it beside the track); before, every street within
  40 m of a gated crossing was.
- **Poles.** No pole of the overhead stands in a street across the line: it is set at the street's near side (or its
  far side if that would leave a span under 11 m).
- **Checks.** Quick tests 242,313/0. Whole line driven both ways on the finished code: 53,205,221 checks, 7 failed (the
  end-of-line ones known before; the 79 of one car at one crossing are gone). Section building: mean 26.4 to about
  28 ms; no crossing section among the slowest twelve.
- **For comparing:** `NO_XING=1` with `build/shot` or `build/test p` draws the streets as before.
- NOT DONE: streets crossing only a branch (the Shore Line, the Mundelein branch) are as they were; ties and ballast
  still lie hidden under the surface; the poles of the branches' own overhead are not moved; no planking is drawn.

## Milwaukee: one street from the terminal over the viaduct; traffic on the track streets; crossings split by the map (0.2.18)

Asked: the street the two tracks lie in to run on as one from the cross street at the foot of the terminal, over the
bridge and down the street beyond, a car able to turn in from that cross street and keep its lane beside the track lane
the whole way; no stray pieces (a fragment of street hung over the bridge's south end); no parking on the bridge; the
platform's end out of the cross street; traffic on the longer street (South 5th) too.

- **The viaduct's roadway runs the bridge's whole length** (`STREET_RUNS`, `src/world.cpp`): to 4,308 m beyond Harrison
  Avenue, where the span ends. It stopped at 4,115 m; the last 190 m of the bridge carried the tracks on a deck of their
  own width with no roadway. From the bridge's north end the street runs on (asphalt, ASSUMED) across Clybourn Street
  (4,327 m), the cross street at the foot of the terminal's platforms, to 4,334 m.
- **The hanging fragment** was a stub of today's 6th Street (the 2002 viaduct's south approach) that the map still had
  beside the old viaduct's south end; with what the map has of 6th Street at the foot of the 2002 viaduct's north
  approach it is no longer drawn (`tools/build_scene.py`: main-street pieces running along within 18 m of the track
  between 3,340 and 4,333 m).
- **The terminal's platforms** begin at 4,338 m (`TERMINAL_PLATFORM_A`), north of Clybourn Street's far walk: they were
  115 m long and began in the middle of that street; now about 101 m. A six-car train (106 m) standing at the bumpers
  still overhangs the street's north edge by a few metres.
- **Traffic.** The scene builder dropped any traffic route a quarter of which lay on our track, so South 5th and South
  6th Streets had none. Routes in the Milwaukee track streets are kept (the cars have lanes beside the track,
  `world_street_lane`). 6th Street's route is made whole: along Clybourn Street from the west to the tracks, round the
  corner on a 9 m radius, down the middle of the street and over the viaduct (where today's map has no street), and on
  down South 6th Street as mapped (13.7 km in all). Clybourn Street's own route and 6th Street's north of it end at
  that junction. So a car turns in from the cross street at the terminal and runs the whole way; no car turns anywhere
  else (a route is one street).
- **How cars move** (`src/traffic.cpp`): a vehicle's heading turns smoothly along each piece of its street (it turned at
  a jump at every point); it slows for a sharp bend (2 m/s2 sideways, no less than 3.5 m/s: it took the corner at 30
  mph); it is eased into its lane as it turns into a track street, and over 60 m where such a street begins or ends
  ahead of it (it jumped sideways there by up to the width of both tracks); its lane stands clear of trains where the
  tracks are wider apart than 3.96 m. Followed with `CARTRACE=hour,seconds,from,to` (`build/shot`): a car from Clybourn
  Street holds 6.5 m left of our track at rail level from the corner to Scott Street, 1,830 m, with no sideways step over
  0.3 m; one coming up holds 2.5 m right of it. KNOWN: at 2,558 m a kink in the mapped line of 6th Street brings a
  southbound car 0.5 m nearer the track for a moment; cars queue at Clybourn Street's west end.
- **No parking on the viaduct**: none was drawn there, and none is on the new part.
- **Level crossings the map splits** (0.2.17 left them broken at 66.42, 67.11, 68.16, 70.14, 70.24, 70.9, 78.71, 80.83
  and 81.04 mi): where the map ends one piece of a street on the crossing or its approaches and begins the next there,
  only the piece that crossed the middle of our track was made a crossing; the other was ordinary street, cut off where
  it lay on the tracks' bed, so a strip of the surface was missing beside the rails; where the two pieces met on the
  track itself there was no crossing at all. Now the piece that carries the street on is part of the crossing, and two
  pieces meeting on the track make one (`crossings_scan_joints`). A street crosses at 13 degrees or more (it was 20:
  the one at 66.42 mi meets the line at 15.5 degrees and was cut off either side).
- **Streets across the line's low bank** (48.19 and 88.83 mi, the rails 2.0 and 2.2 m above the ground) are crossings:
  "on the level" is now within 3.0 m (`X_LEVEL`; it was 2.2), and every crossing's approaches are 22 m long (`X_RAMP`;
  16).
- **A check for these** (`XINGAUDIT=1 build/shot build/sw x`): every street cut off at the tracks' bed without a
  crossing. Four remain, each as it should be: three short stubs the map has lying along the track at a crossing
  (58.45, 58.63, 69.29 mi) and a road that ends at the track (59.22 mi).
- **Checks.** Quick tests 242,313/0. Whole line driven both ways with the rebuilt scene: 53,756,018 checks, 7 failed
  (the end-of-line ones known before). Sections build in 22.9 ms on average. The cars were followed by `CARTRACE`,
  the crossings looked at in renders from above; nothing was driven by hand.

## Banks at a street's edges; the paving's edge across a crossing; walks on a track's bed (0.2.19)

- **What was wrong.** Where a street stood above the ground its roadway and each sidewalk had a skirt of their own,
  each a wall or a slope by turns as the height passed 0.3 m, with heights taken point by point: so the edge was
  jagged, the pieces overlapped or left gaps, and at bridge approaches it changed shape every few metres.
- **Now.** One bank each side, outside the walk (`side_bank`, `street_banks` in `src/world.cpp`). Its height along
  the street is smoothed (three passes), it fades in between 8 and 38 cm so a street lying on the ground has none,
  it slopes at 1 in 1.5 and its foot is sunk into the ground. The strip between roadway and walk is brought up
  to them where the street is raised. A deck's approach keeps its sloped sides but their depth is smoothed too.
- **Colour.** Each point of a bank takes the colour of what it meets (`bank_colour`): the track's gravel within
  3.4 m of a track, otherwise the ground's own colour there (grass, or the city's paving).
- **Across a crossing.** The paving's two edges carry an apron in the road's colour down past the ties and ballast
  to the foot of the track bed's shoulder (the bed's depth plus 12 cm), so nothing is seen under the paving's edge
  and the road reads as banked through the crossing.
- **42.9 mi.** A road lying alongside the line drew its sidewalk over the southbound track once the track no longer
  hid it. Sidewalks, verges and banks now give way within about 3 m of any track (main line or side track).
- **Checks.** Quick tests 242,313/0. Sections build in the same time as 0.2.18 (22.5 and 23.7 ms against 21.9 and
  24.7, timed back to back; a first figure of 27 ms was the machine's load). `XINGAUDIT`: the same four streets as
  before. Looked at in renders: crossings at 21.3, 28.3, 42.9, 45.7, 66.4 and 72.8 mi, bridge approaches at 32.0
  and 86.2 mi, ordinary streets at 5.8, 45.7, 60.5, 70.4 and 92.0 mi. Not driven by hand. Only the drawing
  of streets changed, so the whole-line drive was not repeated.

## Milwaukee: a gap across the terminal's paving; column feet in the viaduct's roadway (0.2.20)

- **Gap at the terminal (93.6 mi).** A swept piece of track (`sweep` in `src/world.cpp`) was laid in whole 5 m
  steps, its length rounded to the nearest. Since 0.2.18 the paved track is cut at the street's two new ends
  (4308 and 4334 m beyond `ROUTE_STREET0`), so the pieces between them and the next section's start are 133, 26
  and 41 m long: one was laid 2 m too long and two 1 m short, the last leaving a strip of ground across the
  terminal's paving at 150,599 m. A piece now ends exactly where its range does (the last step is shortened).
  Ranges a whole number of steps long, which is all the others, come out as before.
- **Black boxes at 92.95 mi.** The first bent of the 6th Street viaduct stands where the ground is almost up to
  the deck; its four columns, of less than no height, were drawn anyway and their feet stood up through the
  roadway. A column is left out where there is less than half a metre for it.
- **91.14 mi (an intersection "always blocked").** Not found. A new tool lists vehicles that stand a long time
  near a place and what is ahead of each (`STANDING=hour,seconds,s[,within,train from,train speed,least]` on
  `build/shot`, using `traffic_car_state`). At 9 a.m. and noon, with the train away, standing 60 m short and
  coming through at 6 and 8 m/s, nothing within 120 m of the line stood longer than a red light lasts. The owner
  said to leave it if it was not obvious.
- **Checks.** Quick tests; renders of the terminal from both ways and of the viaduct's south end. Not driven by hand.

## The Electroliner's cab fan; the gears' note heard from outside (0.2.21)

- Moved 7 cm to the right (to 0.13 m from the cab's centre line, at the same height and distance back): the left edge
  of its guard stood in the glazed partition at the motorman's left. It now stands clear of the partition and of the
  controller stand. Checked in two cab renders.
- **A high note outside the train that is not there inside.** It was the gears' tone (`motorVoice` in `web/sound.js`):
  from outside it was let through up to 2.4 kHz (560 Hz inside) and kept a steady level with the power off, so at 30 m/s
  it sang at about 650 Hz with harmonics at 1.3, 1.95 and 2.6 kHz, coasting or not. What spur gears give at the lineside
  is a growl as the train pulls away, at low speed and under load; running free at speed they are lost in the wheels'
  roar. From outside it is now: a seventh of its old level with the power off; nothing above about 1 kHz and fewer
  harmonics; and falling away with speed (at 30 m/s a fifth of its level at a walk, where it was over half). The same
  voice serves every kind of train and the other trains that pass, so all are changed alike. Inside is unchanged.
  Measured at 30 m/s under power from 14 m: 900-1500 Hz down from -55.2 to -62.5 dB, 1500-3000 Hz from -63.9 to -75.7 dB
  (which is the level with the power off: nothing of the motors is left there). Measured, not listened to. ASSUMED as
  before: the pitch (21.7 Hz per m/s, about 62 teeth on 36 in wheels); no recording was used.

## Vehicles stop at the gate arm; railings across the channel viaduct; buildings east of the track at Loyola (0.2.22)

- **Gates.** A vehicle coming to lowered gates stopped 13 m short of the crossing's middle, whatever the crossing.
  The arms stand where `signal_place` puts them: each clear of the nearest track, so at a street that crosses on
  a slant they are well out from the middle (27.6 m along the street at Foley Road, 38.5 m at South Howell
  Avenue). There a vehicle drove through its arm and stood beyond it; at a square crossing it stopped well short
  of the arm. Now each street knows where the two arms stand along it (`TPath.gate`, measured when traffic is set
  up), a vehicle draws up with its front 1.5 m short of the arm across its lane, and "on the crossing" (where
  nobody stands, and what a vehicle caught there clears) is the ground between the two arms, never less than the
  8 m each way it was.
  Checked at every gated crossing (`GATES=first,last,hour` on `build/shot`: a train brought through at 15 m/s at
  noon; `OLD_STOP=1` gives the rule as it was). Old rule: at 9 crossings a vehicle stood with its front through
  its arm (by 14.6 and 25.5 m at the two named above), and the first vehicle waiting stood from 17.9 m through
  to 9.1 m short. New rule: none through; at all 45 crossings where a vehicle waited its front was 1.5 m short.
  At two crossings (34.96 and 64.59 mi) a vehicle already past its arm when the gates came down took 1 to 2 s
  more than the 4 s allowed to get clear; the same under both rules. Not looked at in a render or by driving.
- **18.68 mi, no railings in the middle of the bridge.** On the North Shore Channel viaduct the bay over the
  water has a truss and no bent; the walk and its railing were skipped along with the bent. Only the bent is
  left out now. Seen in renders.
- **Loyola (15.2 mi), the ground to the south-east.** Coming down to the station the view to the lake was a
  bare field with little behind it. Two causes, neither the width of the strip (the lake is 450 to 550 m east
  of the track here, inside the 520 m the city's buildings are taken to; widening it added nothing and was
  taken out again).
  1. The blocks between the track and the lake from Granville north were rebuilt in the 1960s. The rule for a
     rebuilt North Side lot passed most of them over (it wants older buildings round about, and a lot under
     2500 m2). East of the track from 23,000 to 24,520 m every later building up to 6000 m2 now stands for a
     flat or apartment block of the period, three or four storeys, unless the 1938 photograph shows its lot
     open. ASSUMED: what stood on each lot.
  2. The university's own ground beside the station. The 1938 photograph shows most of it open, and only the
     buildings with a roof on the photograph were kept. **At the owner's request** today's undated outlines
     there (150 to 6000 m2) carry three-storey buildings as well, though the photograph shows no roof on
     them: INVENTED, not what stood there in 1950. They are tagged as invented and go with the N key.
  Counts are in `build/scene_report.txt` under "photo survey verdicts applied".
- **Loyola, counts and checks.** 66 buildings stand in on rebuilt lots and 20 are the invented ones on the
  university's ground (108,392 buildings before, 108,478 now). Quick tests 242,313/0. Wilson Avenue to Howard
  Street driven both ways (`make segment FROM=14 TO=15`; the test numbers only the North Shore trains' own
  stops): 69,900 checks, 32 failed, every one the bridge-clearance check between Wilson and Howard that has
  failed since before 0.1.69 (32 then too). Views to the south-east from the cab rendered before and after.

## Loyola: the university's ground left open (0.2.23)

- The 20 invented buildings that 0.2.22 put on the university's ground beside the station are taken out: the owner
  had not asked for them and the 1938 photograph shows that ground open. It is as it was before 0.2.22: the few
  buildings with a roof on the photograph, and open ground. The 66 stand-ins on rebuilt lots further south (each
  unless the photograph shows its lot open) stay. Read 0.2.22's note on the university's ground with this.
- **Checks.** 108,458 buildings (the 66 stand-ins stay; the 20 are gone). Quick tests 242,313/0. Wilson Avenue to
  Howard Street both ways: 69,900 checks, 32 failed, all the old bridge-clearance check. Landmarks on the
  university's ground (data/prominent.json) are untouched: Mundelein College's tower, Cudahy Science Hall, the
  Madonna della Strada chapel.

## The Loop's two corners: Wells Street dead straight (6.43 mi), Tower 12's curves (5.44 mi) (0.2.24)

- **Wells Street, the tracks straight on south from Tower 18.** The southbound Loop line (`alt`, from
  `tools/build_route.py`) is the map's track, smoothed, with its north end pulled over 40 m onto the track beside
  ours. Measured against the street's line it wandered half a metre out and back within 250 m of the junction, so
  its distance from the other straight track went 3.55, 4.21, 3.9 m: seen end on from 6.43 mi, a bend. The whole
  run from Tower 18 to the curve into Van Buren Street (999 m) is now laid on one line (moved by up to 0.25 m).
  Our own track north of the junction is left as the map has it: the two tracks really spread to 7.3 m apart
  across the Wells Street bridge and close again at the Merchandise Mart (ASSUMED real: the map shows it for both
  tracks, mirrored).
- **Tower 12 (Wabash and Van Buren), as the owner asked: each Van Buren track curving to its own Wabash track both
  ways, symmetric, and the Wabash tracks dead straight across.** The four curves were there, but three were the
  map's lines cut and tied to our tracks (five to seven points, no one radius; the two turning south ran on top
  of one another part of the way), and the track beside ours took a different distance from the map on each side
  of the junction (3.6 and 4.25 m), bending in the middle of it.
  - `build_route.py`: the track beside ours is held at one distance (4.28 m) for 130 m through the junction; the
    southbound line's curve is one arc of 30 m radius tangent to its Van Buren track and to that track.
  - `build_branches.py`: the two Van Buren tracks run straight for their last 60 m on the street's direction
    (taken from 180 to 260 m back, beyond the 4 m jog the tracks make by the State Street station) and both end
    30.0 m short of the Wabash track beside ours; the crossover between them moves with them; the other three
    curves are arcs from those ends, tangent at both ends.
  - As built: the streets meet at 90.1 degrees; inner curves 30.0 m radius both ways, outer curves 34.3 and
    34.4 m; all four leave the Van Buren tracks 30.0 m from the nearer Wabash track. Our track through the
    junction is straight to 14 mm over 130 m and the track beside it parallel to 14 mm.
  - ASSUMED: the radius (the map's own curves there are of about 30 m; 98 ft) and that the junction was laid
    out symmetrically; no track plan of Tower 12 was consulted.
- **Rebuilt:** route, side tracks, CTA courses, scene, maps. The CTA services all still find their courses
  (`build/cta_paths_report.txt`).
- **Checks (0.2.24).** Quick tests 242,313/0. Roosevelt Road to Belmont Avenue driven both ways, northbound up
  Wabash through Tower 12 and round by Tower 18, southbound down Wells and round the new curve
  (`make segment FROM=0 TO=13`): 98,983 checks, 0 failed. Both junctions rendered from the cab and from above,
  and Tower 12 drawn in plan before and after. Not driven by hand.

## The Loop's junctions gone over together (0.2.25)

The owner, driving southbound round the Loop on 0.2.24, found each junction still wrong from the cab (5.45, 5.81,
6.41, 6.61 mi) and asked for all of them to be put right before anything more was published. What 0.2.24 had
changed was real (the published program was rebuilt from its sources and compared: identical) but not enough.

- **Wells Street over the river (6.61 mi).** 0.2.24 left our track north of Tower 18 as the map has it, taking
  the tracks' spread across the Wells Street bridge (7.3 m between them, ours 3 m aside) for real. The owner: no
  bulge, straight ahead. Our track from the end of the Tower 18 curve to the Merchandise Mart curve is laid on
  the line of Wells Street itself (the direction of the map's Wells Street track between Van Buren and Lake;
  the nodes moved by up to 2.9 m), and the track beside it keeps the 3.9 m it has at Tower 18 all the way.
  ASSUMED straight: no source was consulted for the bridge.
- **Wells Street through Tower 18 (6.41 mi).** Three faults in what was drawn beside and along the southbound
  line: the map's own copy of the west track lay on top of the southbound line, a quarter of a metre to either
  side of it once that line had been straightened (doubled rails); the east track wandered 0.3 m; and its last
  55 m swung 2 m out and back to meet our track while ours was still curving. Now (`tools/build_branches.py`):
  every stretch of track that is a copy of the southbound line (within a metre of it on the whole) is put on it,
  round its curves too; the east track is one line parallel to it at 3.90 m from the Van Buren curve to where
  our own track comes onto that line; the crossovers between them move with them. Measured: west track within
  2 cm of the line for 927 m, east track 3.90 to 3.91 m from it.
- **Tower 8, Wells and Van Buren (5.81 mi).** The southbound line's curve is one arc of 34 m (it was the map's
  line smoothed, up to 1.4 m off that); the track inside it turns on 30 m; the two Van Buren tracks run straight
  across the junction on two lines 4.0 m apart; the curve the other way, to the Metropolitan's tracks west of
  the junction, is a 30 m arc leaving the Wells Street track at the same point as the inner curve. The streets
  meet at 90.0 degrees. Only the connections that were drawn before are drawn (one curve westwards): no track
  plan of Tower 8 was consulted, and none was added to make it symmetrical.
- **Tower 12 (5.45 mi).** The four crossovers the map has in the junction's approaches are left out, as those
  beside Tower 18 already were: from the cab the one in Van Buren Street cut across the track just where the
  curves begin, and read as the junction being wrong. Whether they were there in 1950 is not known.
- **Found on the way: where the South Side's 7.3 m came from.** With the bridge straightened, the CTA's South Side
  southbound service could no longer be routed (9 services where there were 10). The map's track 1 is first
  found square across from ours at s = 10,555, on the Wells Street bridge; south of that the builder carried
  the first distance it had all the way to s = 0. That first distance was the 7.3 m of the bulge. So the
  southbound track has stood 7.3 m from ours all down the South Side because of the Wells Street bridge, and
  the 17th Street incline, the South Side's other tracks and the CTA's courses are laid out on it. The South
  Side is pinned to 7.30 m explicitly now (`tools/build_route.py`), so nothing south of the Loop moved: the
  spacing differs from 0.2.24's only between s = 10,320 and 10,715. ASSUMED there, as it always was.
  (An earlier try at reading the Wells Street direction through `south_chain` and `loop_path` was dropped for
  a direct reading of the map's ways.)
- **Checks (0.2.25).** All ten CTA services find their courses. Quick tests 242,313/0. Roosevelt Road to Belmont
  Avenue driven both ways (`make segment FROM=0 TO=13`): 98,983 checks, 0 failed. Measured: the southbound line
  within 2 cm of one straight for 990 m down Wells Street; the track beside ours north of Tower 18 at 3.93 m
  from s = 10,360 to 10,680. Plans drawn of the three junctions; cab views rendered southbound at 6.61, 6.41,
  5.81 and 5.45 mi with the new `CABSOUTH=1` option of `CABVIEW` (its camera stands some 30 m from where the
  game's does at the same reading, so the places are near, not exact). The published 0.2.24 program was rebuilt
  from its sources in a separate checkout and found identical, byte for byte. Not driven by hand.

## Tower 8: two curves each way (0.2.26)

- 0.2.25 kept the one curve westwards that the map has at Wells and Van Buren (from the left-hand Wells Street track
  to the north Van Buren track) and would not add another without a track plan. The owner, on seeing it: "two left,
  two right, right to right left to left". The junction is laid out so, as Tower 12 is: going south and turning
  west, the southbound line's track turns onto the north Van Buren track on 30.0 m and the track beside it onto
  the south track on 34.0 m; turning east the track beside turns inside on 30.0 m and the southbound line outside on
  34.0 m. Each track's two curves leave it at one point, 30 m north of the north Van Buren track, and the two pairs
  mirror one another about Wells Street. The map's one curve westwards is replaced.
- ASSUMED: all of it. No track plan of Tower 8 in 1950 was consulted; the fourth curve is there because the owner
  asked for the junction laid out this way. All ten CTA services still find their courses.

## Tower 12: the fourth curve (0.2.27)

- The southbound line's own curve at Wabash and Van Buren (south Van Buren track to the Wabash track beside ours) had
  no rails under it: the line there is only the path trains follow, and the side-track data held three curves. Seen
  from the southbound cab the corner showed two curves north and one south. The curve is now laid on the line's own
  points (30 m radius), with the rails' height and kind taken from the curve beside it.
- Checked only by one render of each Van Buren corner from above (two tracks each way at both). Published at the
  owner's word without the quick tests or the segment drive; the scene data was not rebuilt.

## Roosevelt Road: one straight centre line (0.2.28)

- Our track followed today's map, which swings both tracks about 8 m sideways round the island platform of 1993, and
  the third (centre) track's room was all taken on the west side: a wide S through the station, nothing symmetrical.
- The station is re-laid (tools/build_route.py) on one straight line from 350 m south of it to 380 m north. The outer
  tracks stand 3.65 m either side of the centre track and close evenly to the two-track spacing (3.63 m) over 60 m
  north of the platforms. Our track moved up to 2.9 m. ASSUMED: no track plan of the 1950 station was consulted.
- Route, side tracks, CTA courses (10 found), scene and maps rebuilt. Checked only by renders from the cab and from
  above; published at the owner's word without the quick tests or the segment drive.

## CTA: too many trains in the Loop, none left for the line north (0.2.29)

- At 8 a.m. the pool of 72 CTA trains was used up: 22 of them Metropolitan trains, sent out every 108 s in the rush,
  with the Ravenswood's and Lake Street's every four minutes onto the same Loop tracks. They stood nose to tail, and
  the North-South line could not start trains (11 at the start of a run, 8 ten minutes later).
- No course now sends a train out more often than every five minutes (src/cta.cpp, spawn_path). ASSUMED interval,
  chosen so the trains move; it is less frequent than the real rush-hour service.
- Counted with CTALIST at 8 a.m. and 5:30 p.m.: Metropolitan 6, Ravenswood 9-10, Lake Street 3, Evanston Express 9-10,
  North-South 12-13 and holding; 47 of 72 trains in use. Noon: North-South 7, 30 in all. Not checked: whether the
  driven Electroliner now gets through the Loop without being held behind a local. Published without the tests.

## Crossbucks, the HUD, and Wisconsin's houses (0.2.30, 0.2.31)

- Crossings without gates: one crossbuck each way, just outside the outermost track; none between tracks, none where a
  piece of the street ends on the track, none set twice, and (0.2.31) none from a piece of street that does not reach
  the track (four extra stood where a side street met the crossing street 20 m off).
- The HUD is layered above the timetable card.
- Houses outside Cook County: the rule of 0.1.x (wood four in five, stucco 8 in 100, brick the rest, from the 1940
  Census of Housing) was undone for every house kept as a stand-in from the air photograph, whose wall was reset to
  brick: around Racine (70.5 mi) 1,066 houses of 1,112 were brick. The rule is applied again after that step.
- Checked by the quick tests and one render each of a crossing and of Racine; the full line was not driven.
- (0.2.32) The rule still missed Racine: Wisconsin's houses do have a parcel record, but one that gives no wall, and the
  rule asked for no record at all. It now applies wherever the record gives no wall material, north of Cook County.

## CTA: trains head-on north of the Merchandise Mart (0.2.33)

- Since 0.2.25 the Ravenswood's and the Evanston Express's inbound courses ran down our own northbound track from
  Chicago Avenue to Tower 18 (about a kilometre), against the outbound trains: at 8 a.m. trains stood nose to nose
  46 m apart north of the Mart, with a line of others behind them, some for six minutes and more. Two ways into Wells
  Street were within a metre of the same length and the course builder took the wrong one; the short lead joining the
  track beside ours to the Wells Street southbound track had been left out in 0.2.25 as a duplicate.
- tools/build_branches.py: the southbound line's Wells Street track is carried 13 m further, to its junction with the
  track beside ours. tools/build_cta_paths.py: against the current of traffic a course pays four times the distance.
  No course now runs south on our track (the Evanston shuttle's turn-back at Howard apart).
- src/cta.cpp: the two directions of the North-South line start half an interval apart (they had all met at once on
  the hour); a local waits for the express only if it will be there within 45 s, and 40 s at most; the least interval
  for a course is the figure now in spawn_path (300 s in 0.2.29, which was an over-correction: the Loop stood because
  of the head-on trains, not their number).
- Measured with CTALIST/CTAWHY at 8 a.m. and 5:30 p.m.; published with the quick tests only.

## The Skokie Valley Route's catenary bridges, the power company's line, and the substations (0.2.34)

Sources: the company's "Cross Section of Skokie Valley Route"; company photographs of 1926 (IRM Strahorn Library: "View
north of Skokie", and a P.S.Co. view of bridges numbered "9" with crossarms on their masts); later photographs of the same
structures (a Skokie Valley station, a gated crossing with a train of standard cars, the Skokie Swift's bridges before
2004), all supplied by the owner and not committed; CERA Bulletin 23 (1941): compound catenary, "primary and secondary
messengers and 4/0 grooved trolley", bridges about every 200 ft on the similar Winnetka overhead; the railway's General
Description of 1958 through Wikipedia: catenary to "the north end of Waukegan", plain trolley wire beyond; the IRM captions'
structure numbers (docs/north_research.md, B3); OpenStreetMap power lines (ODbL).

- **Where:** from where the overhead begins (about East Prairie Road) to 100 m beyond Glen Flora's station (Glen Flora
  Avenue, Waukegan) the main line has compound catenary on steel bridges in place of the wooden span-wire poles. North of
  there the wooden poles are as they were. (They still carry a messenger, where the 1958 description says plain trolley
  wire: left as it was, a separate question.)
- **A bridge:** a square lattice mast either side (0.54 m), a Warren truss girder (underside 8.35 m above the rail, the
  cross-section's 27 ft 6 in; top 9.05 m), quarter-circle knee braces (1.7 m), and over each track a hanger with
  insulators from which the primary messenger hangs, 1.0 m above the contact wire. Where no power line runs beside the track
  (a span of any tower line within 45 m of it; the masts' wires are for where none is at hand) the masts run up past
  the girder to two crossarms carrying the feeders, as in the "9" photograph: on the Niles Center branch until
  today's line comes alongside at 20.7 mi, and on the Lake Bluff curve (39.5-40.1 mi), where no tower of the
  assumed line could stand clear of the Shore Line's tracks and the roads. Sizes not on the drawing are ASSUMED.
- **Spacing:** 76.2 m (250 ft) on straight track; closer on curves by the same rule as the poles (the straight wire's
  middle at most 0.18 m off the track). On the sharpest curves (spans under 30 m, at Lake Bluff and on the Niles Center
  branch) every other support is lighter: two slim lattice poles, an upper steel cross-span from which the messengers
  hang and a lower one with pull-off insulators (form ASSUMED).
- **Wires:** the primary messenger sags 0.62 m in a full span; the secondary messenger runs 0.22 m above the contact
  wire; hangers about every 9.5 m (drawn near only).
- **The power company's line on the strip:** today's 345 kV line stands 5 to 6 m east of our northbound track, a tower
  about every 150 m (500 ft), from the Skokie substation (22.5 mi) to South Upton Junction (39.1 mi), the rhythm of the
  company's structure numbers (292 at Golf Road, 272 at Lake Avenue...: one number about every 500 ft, the bridges
  between with suffixes -1, -2). It is taken as the 1926 line, each tower set at the drawing's place (centre 5.6 m east
  of our track, base about 19 ft square); the scene had left it out as a line on the old roadbed. Each tower carries a
  bridge's east end; on straight track every second bridge is on a tower, as the photographs of a station and of the
  gated crossing show. 165 towers from today's map; 87 ASSUMED at the same rhythm where it has none: Dempster Street to
  the Skokie substation, and South Upton Junction through Lake Bluff, North Chicago and Waukegan to Glen Flora (today's
  line leaves ours at South Upton, and the 1926 one probably did too: beyond it the line is the owner's wish, "most of the
  line", not a record).
- **The second line:** today's 138 kV line, 22 to 29 m east of our track (the cross-section's second tower line, in the
  39 ft 1 in strip; the colour photograph of the crossing shows it beside the line), is kept as it was. It had been
  listed twice from two map files and drawn twice; now once.
- **North of the catenary:** a line of towers on open ground east of the track (10 to 18 m out, spans about 180 m), all
  ASSUMED (251 towers), to the edge of Milwaukee's built-up south side by College Avenue, except where a line of today's
  already runs beside the track. Nowhere in Milwaukee.
- **Clear of everything:** no tower stands on a road, a building, a track, within 80 m of a station's platforms, on or
  beside a railway bridge, under a street bridge, or in water: it is moved up to 12 m (from today's map) or 40 m
  (ASSUMED) along the line to a clear spot, or left out and the wires carried on to the next; a run of fewer than four
  ASSUMED towers is left out. The catenary bridges keep out of streets and off railway bridges, as the poles kept out of
  streets.
- **Level of detail:** the open lattice of bridges and towers (lacing, truss diagonals, tower bracing panel by panel) is
  drawn while a section is within 330 m of the eye; beyond it the same members are plain solid ones, and towers have two
  panels of bracing (world.h, LOD_NEAR: each section has a near and a far mesh).
- **Substations:** the five built for the Skokie Valley line in 1925-26 (Lake Avenue, Kotz Road, Briergate, Old Mill Road,
  Laurel Avenue) at the places in docs/north_research.md, B4; Winthrop Harbor (1924), Kenosha and College Avenue, on
  record without a place, ASSUMED beside their stations. Each a brick house 9 m by 7 m and 6.5 m high, with tall steel
  sash windows, and a fenced yard with three transformers and a 9 m lattice frame bringing down the 33 kV lines (sizes
  and layout ASSUMED). Bose Road (on record, place unknown) is not drawn.
- **ComEd's Skokie substation** (today south of Golf Road, both sides of the line): open fields on the 1938 air
  photograph, so not drawn; whether it was built between 1938 and 1950 is not known.
- **The 1932 route maps** ("The Road of Service") show no tower lines or substations. Against the model's stations they
  add four stops of 1932: North Chicago (18th Street), Holdridge's Crossing, South Kenosha, and Austin Avenue in
  Milwaukee. Not added: whether they were served in 1950 is not known (the 1950 timetable does not list them).
- **Checked:** renders from the cab and from beside the line at a straight stretch, a tower bridge, a gated crossing, a
  station, the sharpest curve, the catenary's two ends, a substation and the line in Wisconsin. Not run, at the owner's
  word: the quick tests and the full line; the browser build compiled for syntax only.

## The Mundelein branch's connections at South Upton on steel bridges; the lattice drawn farther (0.2.35)

- The wye's north leg and the branch from South Upton Tower to Green Bay Junction now have the Skokie Valley's compound
  catenary on steel bridges spanning both tracks, on every tenth piece of track (about 76 m), as docs/NSL_BRANCHES_1950.md
  section 5 gives them (probable: a line in CERA's history and cross structures on the 1946 air photograph). West of the
  Tower the branch keeps its wooden poles, as do the Shore Line, the East Line and the single track east of Green Bay
  Junction (plain trolley wire there is certain).
- Data: data/nsl_branches_1950.json records the Tower (42.2794, -87.8674), where the branch crosses the C&NW on the level;
  tools/nsl_branches.py marks the two connections' tracks east of it with flag 131072. The regenerated
  src/gen/branches.cpp differs from the one before only by that flag, on 383 points.
- Drawing (src/world.cpp, side_bridge_at): the right-hand track of each pair draws the bridges and both tracks' messengers.
  No bridge among our own line's bridges, where another of these tracks lies on the track (the crossover, or the north
  leg's end on the branch), or where a mast would stand in a track; a span without a bridge at one end keeps the plain
  contact wire. As on the main line, a bridge has crossarms for the feeders unless a power line runs within 45 m: those
  near South Upton Junction, where today's line runs beside the north leg, are plain.
- The main line's bridge drawing was split into catenary_bridge_at (any frame) and catenary_bridge (our line's frame); six
  renders of main-line bridges and the junction were byte-identical before and after the split.
- The open lattice of bridges and towers is now drawn out to 495 m (was 330 m), as asked.

## Police and fire lamps face the eye (0.2.36)

- The flashing lamp's glow on a police car or fire engine was two discs fixed in the vehicle's frame, facing ahead and
  astern: from the side it was seen edge-on, a thin red line. It is now one disc drawn each frame at the lamp, turned to
  face the eye (a billboard), and brought 1.3 m towards the eye (at most half the distance) so the body does not cut it.
- tools/shot.cpp: BEACONPIC=hour,s,kind renders the police car or fire engine nearest s with its lamp lit, from the side,
  the front and above.
- The ASSUMED power line north of the catenary (0.2.34: towers beside the track from Glen Flora to Milwaukee's edge) is
  taken out: 249 towers, all of them guesses. The power company's line most likely ended at Waukegan, where it had opened
  its lakefront generating station in 1923 (Waukegan Generating Station; Lake County history blog, GEM wiki), the same
  stretch as the steel catenary; nothing records towers beside the track north of there, and Wisconsin was most likely
  served by other companies (not confirmed). Zion and the line north keep their wooden poles with plain trolley wire. The
  three Wisconsin substations stay (the railway needed them either way). The last tower at Glen Flora now ends the line,
  so the three bridges north of it carry the wires on their masts (no power line beside them). The rebuilt
  scene differs from the one before only by those towers and the one link to them.
- The open lattice of bridges and towers is now drawn out to 740 m (495 m in 0.2.35, 330 m before), as asked.

## Buses in their companies' colours; the lattice drawn to 1110 m (0.2.37)

- Each street's buses wear the paint of the company that ran the buses in the town where the street's middle lies (by
  latitude: Chicago south of Howard Street; Kenosha from the state line to 42.66 N; Racine to 42.84 N; Milwaukee north
  of 42.92 N). Only the buses' paint changed; how many vehicles there are, of what kinds, and how they move is as before.
  - Chicago: the CTA's standard green and cream, the Mercury green, Croydon cream and Swamp Holly orange of its 1950 'L'
    cars and of the Surface Lines' postwar streetcars, chosen to make bus and rail one system (CTA historical calendars;
    chicago-l.org liveries). Laid out as on those cars (green below, an orange line, cream through the windows, green
    above): ASSUMED on a bus. Three in ten still wear the Surface Lines' red and cream with black trim, from before the
    CTA repainted them (CTA calendar); the share and the layout are ASSUMED. The Chicago Motor Coach Co. also ran its
    boulevard routes until 1952 (two-tone green with yellow striping, by one railfan's recollection): not drawn.
  - Kenosha (Kenosha Motor Coach Lines): orange, the colour Kenosha's trolley buses are remembered by (Visit Kenosha);
    the cream window band ASSUMED.
  - Racine (Racine Motor Coach Lines): Brooks Stevens's scheme of 1940, still worn in 1968 (RYDE Racine transit
    archive): silver roof, an orange line at the roof, maroon through the windows, cream sides, maroon skirt.
  - Milwaukee (The Milwaukee Electric Railway & Transport Co., "The Transport Co."): orange (a bus of the company in
    orange, Wikipedia), with ivory above as on its one-man streetcars' orange and ivory; the layout ASSUMED.
  - Evanston (Evanston Bus Co.) and Waukegan and North Chicago (Waukegan-North Chicago Transit Co., a North Shore Line
    company from 1947): no colours found; their buses keep the plain green and cream drawn before.
- tools/shot.cpp: BUSPIC=hour,s renders the bus nearest s from the side and the front.
- The open lattice of bridges and towers is now drawn out to 1665 m (740 m in 0.2.36; 1110 m was tried first), as asked:
  half as far again rather than twice, since beyond about 1.5 km its bars are thinner than a pixel and the extra
  distance would mostly cost frame rate, on phones above all.

## Settings, About, the High-vis HUD, stop areas and name boards (0.2.37)

- Menus: Settings (O, or the sliders button) and About (I, or the info button, showing about.md: the one at the top of
  the repository, which make copies into web/, the folder the site is served from), in the start
  menu and on the phone pad; the timetable card has an × (T or the card button bring it back) and starts put away on a
  phone. Settings' choices are kept in the browser (localStorage): which buildings are drawn by source tag (as N did
  for the reconstructions), and what is shown over the picture.
- High-vis HUD (on by default everywhere): at the upper left, in large figures, the time (with the date), the next stop
  of the train's list and its distance, the next block signal drawn showing its aspect and its distance (only where the
  model has block signals: north of Howard Street), and the next lower speed restriction drawn as its SR board with its
  distance (or the one in force, when none lower is ahead). Feet within 1000 ft, miles beyond. It takes the place of
  the time-and-date bar, which is not shown while it is on. On a phone it stands at the upper right instead, clear of the
  pad's buttons on the left, scaled (from .6 down to .4 at the least) to stand above the power button; on a tablet at
  the upper left, above the buttons there. The program hands the page the next stop's
  number as a new HUD value (HUD_NEXT_STOP_NO); the page now reads all 26 HUD values (it read 24, so the
  turning-the-train messages, HUD_TURN, had never shown).
- The timetable card stands at the upper right and stops 14 px short of the help box, its list scrolling within it; on
  a phone, where there is little room above the pad's power and brake buttons and the High-vis HUD stands over them, it
  stands at the top beside them, right of the pad's buttons on the left, down to the speed box. (The card itself no longer scrolls: a scrolling box that is itself scaled, as on a phone, was drawn with a black
  block below it.)
- A tap on a pad button no longer also counts as a tap on what lies under the finger once it has opened a dialog
  (it switched the first setting).
- Time and date: the bar at the upper left; on at first on a computer, off on a phone (touch, shorter side under 600
  px), as asked.
- Stop areas (off by default): a translucent green strip just above the ties (the rails show over it), 2.5 m wide,
  from 25 m short of each stop's mark to 25 m past it on the train's own track, with a brighter bar at the mark: where
  the front of the train must come to a stand for the stop to count. Drawn for the stops of the run's timetable, or for
  a run without one every stop from its start to where it is bound. Seen from 380 m, clear from 140 m.
- Station names and Landmark names (off by default): a dark board with cream stroke lettering facing the eye, letters
  1.6 % of the picture's height, at most two stations and three landmarks at once, the nearest first and none over
  another, fading in at the edge of reach (a station's 520 m; a landmark's twelve times its height, 600 m to 2.5 km).
  A station's board hangs over the middle of its track 6.4 m above the rail (green, with a cream border); a landmark's
  stands on a thin line over its roof (slate). Each is drawn on its line of sight nearer the eye (a station's within
  80 m, a landmark's a third of the way), so that it keeps its size in the picture without reaching into the buildings
  by the track. The landmarks are the research's lists (data/skyline*.json, prominent*.json, demolished*.json: 160
  names, made into src/gen/placards.cpp by tools/build_placards.py); the stations are the scene's, the southbound
  Loop's on that line, and the Shore Line's and Mundelein branch's own. The stroke font gained B F J Q V X Y Z and
  . , ' - / ( ) : (the cars' lettering uses none of them, so it is unchanged).
- tools/shot.cpp: PLACARDS=mask (1 stations, 2 landmarks) and STOPAREAS=list of stops render them.

## Wrigley Field as it stood in 1950; the speed warning for a curve (0.2.39)

- Wrigley Field has a model of its own (src/wrigley.cpp), in place of the eight boxes it was: the double-deck grandstand
  of 1914 and 1927-28 round the home-plate corner (lower deck from the field wall, upper deck under the roof on its
  columns, ramps and concourses behind out to Clark Street and Addison, cream walls, green seats and steel); the
  bleachers of 1937 along Waveland and Sheffield, shallow in the corners and deep in centre field, behind the brick
  outfield wall under its ivy (11.5 ft high, 15 ft in the corners); the hand-worked scoreboard (75 by 27 ft, its top 60
  ft over the street) at the back of the centre-field bleachers facing home plate, with the clock of 1941 on top and a
  mast with a yardarm and pennants; the field with its skinned infield, mound, bases, plate and foul lines to the
  poles; and the marquee of 1934 at Clark and Addison, blue in 1950 ("WRIGLEY FIELD / HOME OF CHICAGO CUBS"). No light
  towers (1988).
- The plan is today's, which is that of 1950: today's streets fit the 1938 Cook County air photograph to a few metres,
  and its grandstand to today's roof. From OpenStreetMap: the field to its walls (relation 2083717), the pitcher's mound
  (way 98236771), the grandstand roof (way 1265638386), the flagpole over the scoreboard (node 1136462937). Home plate
  is fitted so that the foul lines clear both corners and the line to second base passes within a metre of the mound:
  left-field line almost due north (353 ft to the corner), right-field line almost due east, centre field 38 degrees
  east of north (400 ft lands on the wall). ASSUMED: the decks' and roof's heights (roof 22-23 m), the seats' rake, the
  bleachers' height (to 10 m) and their brick backs, the foul poles' colour and height, the colours of the stands.
- The park's record in data/prominent.json is now one block-wide tier of shape "ballpark", so the scene keeps the whole
  block clear: the five buildings the scene had put there went (today's two video boards of 2015, one of them dated
  1890 from the parcel's record, and three small stand-ins at the right-field corner), and the trees in the block.
  Rebuilding the scene also reshuffled the cemeteries' headstones and the street-density figures (both are laid out
  in sequence); nothing else changed.
- The landmark stands on its own ground (world_ground at its centre), not on the Loop's street level that the skyline
  uses.
- The speed warning (High-vis HUD and the HUD's line) now gives the nearest restriction ahead as one: where it begins
  and the lowest figure anywhere in it. On the 'L' a curve's limit comes in graded steps from its radius (25, 20, 15,
  20, 30 mph within a tenth of a mile), and the warning had run through them one after another.
- The name boards now stand square to the camera (in the plane of the picture), and are drawn over everything but the
  page's panels (a new draw flag, DRAW_TOP: no depth test; drawn last of all, after the cab).
- Stop areas, station names and landmark names are now on by default, as asked (with the High-vis HUD). A choice made
  in Settings is kept in the browser under new names ('electroliner.names', 'electroliner.stopAreas'), and only when it
  is made: 0.2.37-38 wrote 'off' for them at every first visit, chosen or not, and those values are not read.

## Landmarks on their own ground; the stations at Kenosha, Racine and Milwaukee; the gas holders (0.2.40)

- **Every landmark stands on its own ground.** The skyline set every landmark on the Loop's street level (180.6 m),
  so those on higher ground were buried: of 194, ten wholly and eighteen more than half, among them Kenosha's depot
  (ground 10 m higher), the Racine station (17 m), Lake Bluff's Village Hall (27 m), Abbott, the Great Lakes buildings,
  the Lake County Courthouse, Pabst and the Town of Lake water tower (39 m). Now each stands on the ground under its
  centre wherever the map has measured ground there (`world_has_ground`: beside the line, or inside the wide grid's
  stored columns, not its carried-on edge); three with no measured ground keep the old level. Its walls go down as far
  as the ground falls away under any of its ground-floor tiers (7 m under Pabst's brewhouses).
- **Scene buildings clear of the landmarks.** A scene building was left out only where its centre lay in a landmark's
  first tier. Now every tier a landmark stands on counts, and a building whose outline runs into one goes too (76 of
  them; 224 in all with the extra tiers), mostly in the Loop, by Grant Park, at the Willow Street gas works and in
  downtown Milwaukee. Buried, these overlaps had not shown.
- **Kenosha.** The 1922 depot is now our Kenosha station, modelled from the Wisconsin Historical Society's survey (AHI
  9656): "The one-story red brick building has a low-pitched hipped roof, originally covered with green Spanish
  tiles", wide-overhanging eaves with "exposed rafter tails, and triangular knee braces", and "Four large, unfluted
  columns of cast concrete support the broad front veranda"; "Resembling a Craftsman bungalow", "one of several
  standard plans for North Shore depots", probably by Arthur Gerber (src/depot.cpp). Its place: the part of today's
  outline (OpenStreetMap way 676406649, 38 x 59 m with later additions over the right of way) along 63rd Street on
  the east, 12 x 28 m with the veranda. ASSUMED: its size, the doors and windows, the agent's bay on the track side,
  the chimney, the name boards hung from the eave, the paving out to the platform, that the veranda faced 63rd Street.
  The stop had been moved 98 m north across 63rd Street (stations are moved off a street to its far side); a station
  whose own building stands as a landmark now keeps its platforms on that building's side of the street, so Kenosha's
  end 8 m short of 63rd Street, beside the depot (s = 97,754). Where such a building stands, the stand-in station
  house and its lot of cars are not drawn.
- **Racine.** The West Racine station (west of the track, by Washington Avenue) is drawn on the same standard plan,
  its veranda towards Washington Avenue, its name board RACINE: ASSUMED, no description found (the 1933 Sanborn map
  of Racine does not cover West Racine). Its platforms already ran past it; the stand-in house is gone.
- **The Milwaukee terminal.** The head house had been set 24 m north of its place "just beyond the bumpers"; the
  1951 air photograph shows its south wall at the ends of the stub tracks, 31 x 31 m, and there it now stands. Its
  model (src/depot.cpp) follows the sources: "A one story brick terminal", architect Arthur Gerber, "It had a capacity
  of three 5-car trains" (Street Guide to Old Milwaukee); "three stub tracks at high level platforms" (Jim Boyd,
  Railfan & Railroad, January 1988); and photographs of about 1951-62 (The Trolley Dodger; Milwaukee County Historical
  Society; railpictures.net): very dark brown brick with light grey trim at the base, the cornice and the coping;
  square piers above the parapet with stepped grey caps, fluted grey pendants and globe lamps; dark green window
  frames; a flat canopy over the Michigan Street walk on posts at the kerb; the corner entrance under a canopy
  lettered NORTH SHORE LINE; a long 6th Street front of large windows; a higher roof edged in red tile; and on the
  corner of the roof, on guy wires, NORTH / SHORE / LINE in red neon on a dark green panel (it glows red after dark).
  The platforms are now high (at the cars' floor), wooden, each under its own umbrella canopy on one row of steel
  columns with curved ribs, with pipe railings at their south ends. ASSUMED: the heights, the bays, the back wall, the
  raised roof's form, the canopies' sizes. Two tracks of the three are modelled.
- **No room for a longer train there.** The tracks ran from Clybourn Street to the head house's wall, about 102 m of
  platform; the terminal held "three 5-car trains". A five-car train of 700s (87 m) fits; a six-car train (105 m)
  stands 3-4 m out over Clybourn Street's north walk even at the bumpers.
- **Gas holders.** The holders at Peoples Gas' Willow Street works (two), the Public Service Company's at Oakton and
  McCormick, Milwaukee Gas Light's West Side works (four) and Kenosha's (two) were drawn as round buildings with rows of
  windows. They are now column-guided telescoping holders (src/gasholder.cpp): a ring of steel guide columns with a
  girder at the head of each tier and crossed ties in each bay, round the water tank and three lifts under a shallow
  domed crown. ASSUMED: the columns and tiers, and how far up each holder's lifts stand (varied from holder to holder).
- **Next stop.** Both HUDs give the next stop of the run's own timetable, by name ("next stop Wilson Avenue, 4.00
  mi"): the page sends the run's calls to the simulator whether or not their stop areas are shown, and the next stop
  is the next of them. Name boards still show at every station.
- **Name boards for long names.** A landmark's name over 34 letters now loses what follows a comma or a dash, then
  what follows "and", and "North Shore Line" becomes "North Shore", before it is cut at a word: the Harrison Street
  shops read "NORTH SHORE HARRISON STREET SHOPS" (cut, "shops" was lost and they read as a second station), the
  Milwaukee terminal "NORTH SHORE MILWAUKEE TERMINAL".
- **Phones.** The pad's horn and bell now stand on the right, over the emergency brake (bell highest), and the nine
  small buttons have come down into the bottom left corner in their place; the High-vis HUD is scaled to clear the
  highest button under it (the bell on a phone), and the timetable card stands clear of every button on the right.
- **A free run has a card too.** The card belonged only to a scheduled run, and a phone's menu starts with a free run
  chosen (so that Start works at once): the pad's card button showed nothing. A free run's card lists its stations in
  the order it reaches them, how far ahead each lies, and where the train has stopped; it follows the run back when the
  train changes ends at the end of a run, and starts again with R.
- Tools: `build/shot` takes SPOTW (views placed by map coordinates, for places beyond the end of the track) and
  SKYGROUND (each landmark's ground, slope and nearness to the track, and scene buildings running into it).

## A loading screen; stop areas in Milwaukee's streets (0.2.41)

- **Loading screen.** From the first paint until the first picture is drawn the page shows the start screen's title over
  a bar and a line saying what is happening: the simulator coming down (megabytes so far, of 19.9), the simulator
  starting and building the landmarks and the line, the maps and timetable coming, the first view being drawn. The
  figures are what comes over the wire: the site sends the simulator gzipped (19.9 MB of it as 8.8 MB), and the size it
  gives is then the compressed one, while the browser hands the page only the unpacked bytes as they come. So the
  file's own size is written into the page when it is built (`tools/stamp_wasm_size.py`, from the Makefile:
  `data-wasm-bytes`); the bar goes by it, and what has come over the wire is scaled from the bytes unpacked.
- **The version on the About page**, at its foot: read from `version.txt`, so it follows each release.
- **Stop areas in the streets.** In Milwaukee, where the track lies in the paving (from Harrison Avenue north), the
  street comes up to the rail heads, and the green strip, drawn at the ties' tops, lay under it unseen: National Avenue,
  Greenfield Avenue, Mitchell Street, Harrison Street and the terminal had none. There it now lies on the paving
  (`world_track_paved`).

## Water towers; a switch for the standard HUD (0.2.42)

- **Which towers.** The towns' towers that stood in June 1950 within sight of the line, as far as research could
  establish them (`data/water_towers.json`, a new landmark file; shape `watertower`, `src/watertower.cpp`):
  - *Northfield, at the west end of Tower Road*, 150 m east of the track at mile 27.4: an elevated steel tank on
    four legs. It is in the 1938 Cook County air photograph and on the 1953 USGS Park Ridge sheet ("Water Tower",
    between the tracks and US 41); its owner, date and size were not found. Sized from its 1938 shadow: tank 13.5 m
    across with a hemispherical bottom; the legs' shadows and the riser's make five lines, so four legs, spreading to
    about 9.3 m from the centre at the ground; roughly 400,000 gallons and 46 m to the roof's top. The height rests
    on the sun's elevation that day, which is not known: a winter sun about 27 degrees up makes the shadow fit a
    standard tank (a summer sun would make it impossibly tall). Its roof shows bright white from above, as aluminium
    paint does. ASSUMED: no name painted on it (the owner is not known); a red obstruction lamp on the finial
    (Glenview naval air station lay 3 km west).
  - *Highland Park Water Tower* (1929-30, Coffin, Pearse, Greeley & Hansen; NRHP), 1.55 km east at mile 31.9: a
    brick octagon 38 m high, 17.5 m across the flats (OpenStreetMap), modelled from a 2012 photograph: dark red-brown
    brick on a limestone base, the walls battered a little, a tall stone-framed arched recess on every face with a
    column of small arched louvres (staggered face to face), stone roundels by the crowns, a stone belt course, a top
    stage of three small arches to a face, a stone cornice; the door under a stone pediment with a bronze tablet,
    towards Green Bay Road.
  - *Fort Sheridan Water Tower* (1889-91, Holabird & Roche), the Army post's, 2.5 km east at mile 34.1: built 227 ft
    high, lowered 58 ft in 1949 (losing its red tile roof) to the 169 ft (51.5 m) it had in 1950 and has today.
    Modelled from a 2020 photograph of the top: a square shaft of creamy yellow brick with a round turret at each
    corner under stone caps, a line of stair windows up each face, the road arch through its foot, a belvedere with
    cut corners, three arched windows to a face, a frieze of little brick arches, a copper cornice. ASSUMED: its
    plan's size (9.8 m) and which way it faces.
  - *Racine's west-side standpipe* (1930, 2.75 million gallons), 2 km west at mile 70.4: probable. The city "erected
    west of the city" a standpipe of that size in 1930; the 1958 USGS Racine South sheet has a water tank at Perry
    Avenue, where a storage tank 27 m across stands today (OpenStreetMap). Drawn as a broad riveted drum 18 m to the
    eaves under a low cone, with a handrail round the roof's edge and a hooped ladder. It stands off the model's
    mapped ground, so its record gives its ground's height from the USGS elevation there (219.3 m); off-map
    landmarks otherwise stand at the Loop's street level, 39 m lower.
- **Not placed.** Zion's 1925 tower (100,000 gallons, 100 ft): its site was not found. Lake Forest's 1928 tank: on
  the Shore Line south of Lake Bluff, which the model does not have. The "Wilmette Water Tower" mapped 70 m from the
  line was built after 1953 (in 1938 the place had small round fuel tanks). No evidence was found of a water tank in
  downtown Skokie in 1950, nor near the line in Waukegan or Kenosha. Highwood's tank (1 million gallons) is likely
  later. Already in the model: the clock tower of Great Lakes' Building 1, which holds a tank, and Milwaukee's
  Town of Lake tower.
- The towers carry name boards like the other landmarks.
- **The Kenosha depot's rooms, through its windows.** Close to (inside the landmarks' near distance), the depot's windows
  and doors are cut through its walls, glazed with clear glass set back in the brick, and the rooms behind are drawn,
  by day a little dimmer than out of doors and after dark in their own lamplight (`depot_rooms`, drawn with indoor
  light like the trains' interiors). Within 750 m only: farther off the depot has solid walls and dark panes that light
  at dusk. No plan or photograph of Kenosha's inside has been found. Its sister station at
  Mundelein, of the same plan, was photographed inside when new (IRM, NSL negative 997, 15 July 1926): one long
  waiting room walled in face brick on a light plinth up past the windows, a plaster frieze, a dark wooden cornice, a
  flat plaster ceiling, a terrazzo floor with dark bands, white opal globes hanging on stems, cast-iron radiators under
  the windows, glazed doors to the trains. The line's 1925 waiting rooms at Dempster Street and Oakton Street add heavy
  oak benches with arms, back to back, and the agent's ticket window. ASSUMED: the plan (the baggage room at the rear,
  the agent's office in the middle on the track side with its bay), the benches' places, the clock over the ticket
  window, the drinking fountain, the office's desk, ticket case and safe, the baggage room's truck and trunks.
- **The stations at Racine, Zion, Edison Court and North Chicago Junction** in place of the stand-in houses and canopies
  (`station_model` in `src/depot.cpp`; records in `data/stations.json`, and Racine's in `data/prominent_wis.json`):
  each a building under a hipped roof with a canopy on posts along its platform, name boards hung from the canopy,
  lamps under it, the rooms seen through the windows within 750 m (a waiting room, the agent's office and ticket
  window, benches, a stove in a frame station, radiators in a brick one). From the line's own photographs (the Illinois
  Railway Museum's Strahorn Library, NSL negatives), the Trolley Dodger's and the city of Racine's:
  - *Racine* was not Kenosha's twin, as the model had it: a frame building with horizontal siding under a hipped roof,
    a deep canopy on square timber posts with lamps under it and a black RACINE board (1956, 1963), and beside it the
    flat-roofed glazed waiting shelter of 1923, its walls of many small panes between two square pillars, glazed double
    doors with side lights facing the track (28 May 1923, and the winter view west from the street). West of the track.
  - *Zion*: "massive", standing by 1911 and pulled down soon after 1963. Red brick, a low hipped roof of red-brown
    tile, a square tower at the north end with round-arched windows one above another and a steep pyramidal tile roof
    with a finial, the canopy of the same tile on dark posts with curved brackets running on beyond the building at both
    ends as an open shed; across the tracks a long open shelter. East of the track.
  - *Edison Court*: "Waukegan's ancient, wooden Edison Court depot" (First & Fastest, 2021). East of the track a frame
    building under a low hipped roof with deep eaves running on over the platform; west of it a long low canopy on
    timber posts with knee braces (about 1930).
  - *North Chicago Junction*: "wooden platforms wrapped against a sharp main line curve" (Railfan & Railroad); a frame
    building whose deep roof runs out over the platform on square timber posts (1926). East of the track.
  - Each stands with its floor at its platform's level (and clear of the ground under it): at North Chicago Junction,
    where the line runs on a bank 2 m above the ground about, on a base that high on its low side.
  - ASSUMED: all the sizes (Edison Court's roofs measured roughly from the 1946 air photograph), the frame stations'
    colours (cream or buff siding, dark green trim), the doors and windows, the canopies' and shelters' lengths, which
    end Racine's shelter stood at, the rooms and their furniture.
- **Standard HUD switch.** Settings has a "Standard HUD" switch above "High-vis HUD": off, it hides the box with the
  speed, the power or brake and the lines under it; the controls, the phone's pad and the help stay. It is on unless
  switched off, and kept in the browser once chosen.

## Seven churches modelled; the churches' bells, and their music in December; 3D sound; the help's keys as buttons; full screen (0.2.42)

- **The seven landmark churches nearest the line** (St. Stanislaus, St. Vincent de Paul, St. Stephen Lutheran, St. Ita's,
  St. Ignatius, the Basilica of St. Josaphat, and St. Michael's in Old Town) are modelled in full by `src/church.cpp`
  from `data/churches.json`. Their windows are stained glass that glows after dark, and within 750 m you can see in to
  the vaults, pews, altars and lamps. Sources: St. Michael's: Wikipedia, and Commons photographs of 2014 and 2018 (red
  brick and white stone, central clock tower, copper spire, blue vaulted hall interior). St. Vincent de Paul: Wikipedia
  (Egan 1897, Indiana limestone, 140 ft towers, four crossing columns, Mayer of Munich glass, south rose window lost in
  1955) and a Commons photograph. St. Stephen Lutheran: Wikipedia and the congregation's history (Uehling and Griswold
  1901-02, red brick with limestone, tower of 1879 with an E. Howard clock). St. Ita's: Wikipedia, Open House Chicago
  (Schlacks 1927, Bedford limestone, 120 ft open bell tower) and a Commons photograph. St. Ignatius: The Catholic New
  World, 2000 (Schlacks 1917 after the Gesu; six monolithic columns; a six-storey bell tower; a baldachin; no columns
  inside). St. Josaphat: Wikipedia (Brielmaier 1901, stone of Chicago's old Post Office, after St Peter's, decoration of
  1928) and Commons photographs of the exterior and interior. St. Stanislaus: Wikipedia and a Commons photograph
  (Schmidtner 1873, cream brick twin towers with clock stages and onion domes, shown in their pre-1962 copper).
  Positions and footprints come from the OpenStreetMap-based records. ASSUMED: heights, plans and the insides' layouts
  (no measured drawings were found); St. Ita's tower at the south-east corner from a photograph; St. Ignatius's
  campanile's place and form, and no dome; St. Stephen's 45 m steeple; St. Josaphat's dome as weathered green copper.
- **Bells at every landmark church** (the 18 records in `data/*.json` whose names say church, cathedral, basilica,
  chapel or seminary; listed by `tools/build_skyline.py` as `SKYLINE_CHURCH`, heard to 3 km through `src/sound.cpp`
  and rung by `web/music.js`): the Westminster quarters on four bells and the hour struck on a fifth, at every quarter
  hour (one change at the first quarter, two at the half, three at the third quarter, four before the hour and then
  the strokes, the first on the hour), from 7 a.m. to 10 p.m.: silent at night, as a chiming clock's night silencer
  kept it, but for three midnights (going into Christmas Day and the New Year, and at the end of the night nearest the
  winter solstice). The twelve Catholic churches among them (all but the Chicago Temple, Moody Church, St. Stephen,
  Calvary Presbyterian, Trinity and St. John's Lutheran) ring the Angelus at 6 a.m., noon and 6 p.m. on the great bell,
  after the clock has struck: three strokes three times over, each time a pause for the prayer, then nine. Each bell is its partials as a church bell has them, each dying away at its own rate (hum,
  prime, tierce, quint, nominal and above, the hum and prime doubled a little apart for a bell's slow beat), with the
  clang of the clapper. The bigger the church (by its height), the deeper its bells; no two church clocks agree, up to
  20 s apart. The air takes the high partials off with distance. ASSUMED: that every one of them had a ring of bells
  and a clock that struck (many had bells; few had the Westminster quarters), the pitches, the pace, the hours of the
  night silence, and that every Catholic one rang the Angelus.
- **Music in December, 10 a.m. to 10 p.m.** (game time): from each church a steady stream of pieces chosen at random,
  3 to 5 s apart, stopping only while the bells ring (a carol is sung to fewer verses where that is what fits in before
  them), heard through the walls in a cathedral's reverberation (made, not recorded: about 4.6 s in the low notes and
  2 s in the high, after early echoes off the walls). The best-known carols come up three times as often as the rest.
  - *The carols and hymns* (53, `web/music_hymns.js`, made by `tools/build_music.py`) are the four-part settings of the
    Open Hymnal Project (openhymnal.org), read from its ABC sources: those of Christmas, Advent and Epiphany whose
    music and setting the Open Hymnal states to be in the public domain, music written before 1900 (some settings are
    from hymnals of 1900-1922). The choir sings them with the organ after the organ has played the introduction the
    score marks, two or three verses, the middle one softer, the last broadening at its close.
  - *The orchestral and other pieces* (9, `web/music_orch.js`, made by `tools/build_music.py` with `tools/midi.py`
    from the Mutopia Project's MIDI files, each track given its instrument or voice; every one in the public domain,
    the music and the edition alike): Handel's Hallelujah Chorus; the opening of Corelli's Christmas Concerto; Adam's
    Minuit, chretiens for a soloist and organ; Bach's In dulci jubilo, BWV 751, for organ; Bortniansky's Kontakion of
    Christmas; the Polish carol Nuz my dzis krzescijani (1586); Jarman's Lyngham; the Ave Marias of Gounod and of
    Schubert (its first verse). Left out because their editions are not in the public domain (Creative Commons
    Attribution): the rest of Messiah (Mutopia), and the Nutcracker arrangements on IMSLP.
  - *The Dance of the Sugar Plum Fairy* (Nutcracker Suite, Op. 71a), transcribed here by hand, part by part and bar
    by bar, from the first edition of the full score (Leipzig: D. Rahter, and Moscow: P. Jurgenson, 1892, plate 319),
    which is in the public domain; the transcription, `tools/scores/sugar_plum.abc`, is dedicated to the public domain
    too, and `tools/build_music.py` reads it into `web/music_orch.js` with its dynamics, hairpins, accents, pizzicato
    and arco. All 52 bars and every part: celesta; three flutes, oboe, cor anglais, two clarinets, bass clarinet, two
    bassoons, horns; strings. The notes were read off scans of the score at 400 dpi with the help of a small
    notehead finder, each bar checked against its harmony and the other parts. The celesta is taken at the pitch the
    score writes it: that keeps the whole part, the return marked an octave higher included, within the four-octave
    compass of Mustel's celesta (C4-C8). ASSUMED: the tempo (a quarter note at 60, Andante ma non troppo; 1 minute 44),
    the voicing of a few close chords in the inner parts, and the horns' notes in bars 23 and 27. Not used: a modern
    engraving of the flute parts (Breitkopf), whose status is uncertain.
  - *The voices* are all FM, like the train's: a choir (two singers to a part, a little apart in pitch and time, the
    vowel "ah" made by filters over a buzz rich in harmonics, and a carrier near the third formant for a trained voice's
    ring), the organ (8 ft and 4 ft, the bass with a 16 ft pedal), and strings, woodwinds, brass, celesta, harp and
    timpani for the orchestral pieces.
  - `tools/render_sound.js` renders what the synthesizer makes of a church at a given game time, ahead of real time,
    to a WAV file (for checking by ear).
- **Two midnights' music**: after the twelve strokes that begin Christmas Day, every landmark church plays Joy to the World
  (the organ's introduction and three verses), and after those that end the night nearest the winter solstice (the
  night of December 21 in 1950, worked out each year from the sun's place), the Dance of the Sugar Plum Fairy; one
  piece, and then nothing more that night. `src/sound.cpp` says which night it is (`midnight_piece`).
- **3D sound**: every sound is now heard from its direction around the camera. The simulator gives each source the
  way to it in the camera's frame (right, up, behind), and the page places it with a Web Audio PannerNode. On a
  computer the panner uses HRTF, a head's own filtering, so that a sound ahead, behind, above or below can be told apart
  as the view turns; on a phone or tablet it stays left and right only, as before, since HRTF costs more there and is
  mostly heard through a loudspeaker. The panner only places a sound; its loudness with distance is set by the
  synthesizer as before, and the driven train heard from inside it is not placed at all. A church's bells and music are
  placed the same way, with 2.6 dB added under HRTF to keep their level.
- **The help's keys are buttons** (desktop): each does what pressing the key does, the power, brake and horn for as
  long as it is held.
- **Full screen**: F, the help's F, a button on the start menu beside Settings and About, and one on a phone's pad.
  Not offered where the browser has none (Safari on an iPhone): there the page added to the Home Screen opens without
  the browser's bars (`apple-mobile-web-app-capable`).

## The Town of Lake tower and town hall modelled (0.2.43)

- **The Town of Lake Water Tower and Municipal Building** (Milwaukee, 4001 South 6th Street, 100 m west of the line; built
  1938-40 for the Town of Lake under the WPA, engineer William Darby), until now a plain stack of boxes, is modelled
  (style `deco` in `src/watertower.cpp`) from the Wisconsin Historical Society's record (HI109581) and its photographs
  (the 1940s to the 2010s), the building's outline on OpenStreetMap (way 663961974) and the 1951 air photograph:
  - *The tower*: an octagon of poured concrete 19.5 m across the flats round the steel frame of a million-gallon tank,
    nine storeys to its coping (40 m), a metal dome on a low drum over it (45.6 m to the top). High on each face a tall
    window of light steel sash, gridded: one in the middle of the front and of the back, a pair on each side, one on each
    face between; a deep slot over each; fine grooves running up from the slots to the coping and down from the windows;
    lower down, two rows of windows looking out over the offices' roofs.
  - *The offices*, on OpenStreetMap's plan, a square 40.5 m each way with a notch in the middle of each side: one-storey
    wings at the corners, three windows of three lights along each outer face; a two-storey block round the tower's foot
    between them; and in the notch towards 6th Street, 2.2 m behind the wings' fronts, the entrance pavilion, 12.2 m
    high: a bay recessed between plain piers with the bronze doors up three steps between cheek walls, a lamp either
    side, scallops over the doors, a dark panel, a tall window over that, and a slot high up.
  - The tower stands in the middle of the plan: on the 1951 photograph its top leans north-west of there, as tall
    things lean away from the camera.
  - Within the landmarks' near distance the windows and doors are cut through the walls and their glass set back;
    farther off the panes lie on unbroken walls.
  - ESTIMATED from the photographs' proportions (no figure was found written down): every height (the walls 40 m, the
    drum 0.6 m, the dome 5 m, the wings 5.6 m, the middle block 9.5 m, the pavilion 12.2 m) and the windows' sizes.
    ASSUMED: the faces no photograph shows (the back and the far side as the faces opposite, a side door in each other
    notch); the concrete's colour, buff as colour photographs of today show it.
- **Its grounds.** On the 1951 air photograph the town hall stands alone on lawns cut by walks inside a loop drive about
  90 m across. The scene had houses there: stand-ins read off the same photograph for the ground the freeway took later,
  and one more from the photo survey, all misreadings of the lawns and the building itself. A landmark's record may now
  give its grounds (`grounds`: a box about it), and the scene builder keeps other buildings and trees out of them, last of
  all (`tools/build_scene.py`, `GROUNDS`). Nine stand-ins go, two of them from under the model's own walls (its plan is
  now OpenStreetMap's, 40.5 m each way, where the old boxes were 30 m deep). Taking houses out of the scene draws its
  generic trees anew, as any change to its houses does: their shapes, and the trees scattered in the parks.
- The tower's name board stands at the dome's height (45.6 m; it was at 38 m), and Racine station's board moves 19 m to
  stand over the station building, where 0.2.42 placed it (the boards had not been made again since).
- **Rooms through the windows out to 1 km.** The stations' and the churches' rooms are drawn through their windows out to
  1,000 m (it was 750 m), so that the change to solid walls and dark panes comes farther off, where a window is a pixel
  or two across.

## The high-tension lines followed whole; the power company's substations (0.2.44)

- **The lines run on unbroken.** Today's 138 kV lines (OpenStreetMap) were taken a way at a time, each only where it ran
  beside the track and only within the modelled ground, so a line stopped wherever the map happened to split it into
  ways, where its next way turned away from the track, at the ground's edge, or where it crossed the railway. Now a line
  that runs beside the track (three towers or more within 70 m) is followed on from each loose end, way by way (the same
  kind of line first, then the way going on straightest), until it meets another line drawn here, ends at a substation,
  or runs out past 6 km from the track: lines that turn away from the track now march off into the distance past the
  modelled ground's edges (standing at the height of its edge), and a tower that would stand on the track is left out
  with the wires carried over to the next. A tower where two ways meet is one tower; at seven junctions a second stands
  beside it to carry the other way's wires. A link that would close a loop of towers is never made. Still not taken: a line standing on the old roadbed itself (built after the
  railway closed) and a substation's bus work (towers under 25 m apart; it was 60 m, which threw out the short ways of a
  junction's dead-end towers, 35-40 m apart). A second extract of today's map along the whole line (lines and
  substations; `build/power/lines_corridor.json`, not kept in the repository) joins the three older ones, which had a
  gap at the state line and no substations. 699 towers on these lines (about 300 before).
- **Where each line ends.** Every line end (25) now comes to a substation, the line's last tower beside the yard:
  ComEd's Skokie-Oakton Street (18.9 mi, beside the track), Devon (2.6 km out), Evanston (3.2 km), Skokie 138 kV and
  345 kV (22.4 mi, beside the track), Elmwood (24.6 mi), North Chicago (2.5 km), two unnamed yards at Kenosha (one beside
  the track at 62.0 mi) and one at 65.8 mi, Saint Rita in Racine, Oak Creek Station and Branch. An open question: Oak
  Creek Station is the switchyard of the Oak Creek power plant, which opened in 1953, so the two lines that run east to it
  from the track at 79.2 mi were most likely built for it, after 1950.
- **The substations** a line drawn here ends at or passes through are drawn too (`build_yards` in `src/world.cpp`; 12 of
  them), on today's outline: a gravelled yard lying on the ground, a chain-link fence round the outline, and laid out
  along the rectangle that best fits it, as far as each piece falls inside the outline, a row of lattice frames with the
  bus strung between them on insulators, transformers with their radiators and conservators along one side, oil switches
  on legs along the other, and a small brick control house at one end. Buildings and trees inside an outline (or within
  3 m of its fence) are left out: a tree, and three houses at Kenosha (62.0 mi) that today's map draws inside the yard's
  outline (which of the two stood there in 1950 is not known). ASSUMED: that each yard stood in 1950 as the lines did;
  its equipment and their layout (after the pattern of yards of the 1920s to 1950s).
- Towers more than 1.5 km from the track draw their bracing plain even when near, to keep the far lines cheap.

## The Aragon, the Uptown National Bank and the Riviera modelled (0.2.44)

Uptown's three landmarks at Broadway and Lawrence, where the North Shore's trains ran through on the 'L' past Lawrence
station, until now stacks of boxes, are modelled as they stood about 1950 by `src/uptown.cpp`. A landmark's record may
now say `"model"` (its `kind`, `plan_m` and the street grid's angle, `grid_deg`): `tools/build_skyline.py` then writes one
tier of shape `model` for it and a row of `SKYLINE_MODEL` (its kind and the grid's direction, 1.1 degrees off the frame's
axes here), and `skyline_build` hands it to `uptown_model`. Each is drawn whole within the near skyline's 4.5 km and as
its masses beyond (triangles close and far: the Aragon 28,800 and 60, the bank 28,600 and 750, the Riviera 6,500 and
210). The Uptown Theatre beside them is unchanged.

- **The Aragon Ballroom** (1926, Huszagh & Hill; interior John Eberson), 1100-1110 W. Lawrence, a few metres east of the
  track at Lawrence station, from the exterior photograph of about 1935 (Chicago History Museum, via photos.com),
  photographs of 2020 (Wikimedia Commons) and OpenStreetMap's outline (way 31293839, 45.6 x 63 m):
  - *The street fronts* on Lawrence and Winthrop: red-brown brick in a raised diamond pattern (diamonds 1.2 m across and
    2.1 m high, a cross of headers in each), a band of headers, a table of stepped corbels and a red tile coping at 15 m;
    the shops all along the ground floor, 4.3 m high, in dark terra cotta with spiral colonnettes and a frieze of tiles;
    tall frames of cream terra cotta (aediculae) from the shops up to 12.3 m, each a tall window of art glass between
    pilasters with a border of green glaze, a band with a mask, consoles and urns under a shelf, and over it a round-headed
    window between scrolls under a shell: two on Lawrence either side of the entrance, five on Winthrop; small windows.
  - *The corner pavilions* (south-east, south-west, north-east): stucco from the shops' band up, a little higher than the
    walls (the cornices 15.7 m, the crests to about 17.5 m); each street face three bays between twisted columns on lion
    heads under capitals, a tall window with an iron balconette under a coat of arms (a quartered shield in a scrolled
    cartouche), a window either side and one under it; shells under a frieze of herms and green-glazed palmettes, the
    cornice, urns over the columns and a shell crest over the middle.
  - *The entrance* on Lawrence, 4.2 m west of the front's middle: the marquee of the c. 1935 photograph (BEST DANCE MUSIC
    IN AMERICA, DANCING on its ends, an ARAGON crest in lights) and over it the blade sign, ARAGON down both faces in
    bulbs inside a line of red neon, 6.1 m to 24.7 m with its scrolled crown.
  - *The west wall* on the alley against the 'L' and *the north wall*: common brick between piers, the ballroom's exits
    with fire escapes, small windows. *The roof*: a low vault behind the parapets.
  - *After dark* the sign, the marquee and the shops light at dusk, and the art glass of the pavilions and the aediculae
    glows in its own colours, amber with cream, rose and a little blue (stained glass to the renderer, gfx.h).
  - ESTIMATED from the photographs, their scale taken from the pavilions' widths on the plan and from the brick's
    diamonds on frontal photographs of 2020: every height (the shops' band 4.3 m, the coping 15 m, the pavilions'
    cornices 15.7 m, the sign 6.1 to 24.7 m; the record's height is now 15 m and its top 24.7 m, where they were 20 m and
    26 m), the entrance's place, the aediculae's and the windows' sizes, the marquee's size. ASSUMED: the west and north
    walls, which no photograph found shows; the marquee's texts and the sign's colours in 1950 (those of about 1935);
    the art glass lit every night (there were dances most nights); the roof's form.
- **The Uptown National Bank building** (built 1924 for the Sheridan Trust and Savings Bank, Marshall & Fox, eight
  storeys; raised to twelve in 1928, Huszagh & Hill; the Uptown National Bank's from 1937), Broadway at Lawrence, 70 m
  west of the track, from photographs of 1926 and 1942, the view from the 'L' of about 1959 (Cinema Treasures, on the
  Riviera's page), photographs of 2025 (Wikimedia Commons) and OpenStreetMap's outline (way
  130893974):
  - *The base* over the whole lot (a trapezoid: Lawrence on the north, Clifton on the east, Broadway's diagonal on the
    west, the corner a quarter round): rusticated white terra cotta on a granite plinth, the banking room's two-storey
    windows over bronze spandrels with shops and doors under them, the third storey, a frieze with UPTOWN NATIONAL BANK,
    the Greek-key band and a cornice at 14.6 m.
  - *The tower*, L-shaped round a court open to the south-east (wings 17 m deep along Lawrence and Broadway): two orders of
    fluted Ionic pilasters four storeys high with paired windows and reliefs between them, the frieze storey of 1924 and
    the band of its old cornice between them, the deep crowning cornice of 1928 with modillions and dentils; the quarter
    round with pilasters of its own; the court's faces and the south wall in tan brick with their windows, a fire escape
    on the Lawrence wing's east end; the elevator penthouse and a flagpole.
  - *The south wall's painted sign* as the c. 1959 photograph shows it: UPTOWN NATIONAL BANK in white on green, OFFERS
    LOANS FOR AUTO PERSONAL HOME in a cream oval, RESOURCES OVER 70 MILLION.
  - *After dark* the banking room and the shops light, and the offices one by one; no lit sign was found.
  - ESTIMATED: the storeys' heights (the base 14.6 m, storeys of 3.65 m, the frieze storey 3.95 m; 50.65 m to the roof,
    53.5 m to the penthouse's top), the wings' depth and the court, the penthouse. ASSUMED: the painted sign of about
    1959 there in 1950 (in 1926 the wall carried the Sheridan Trust's name); the court's walls.
- **The Riviera Theatre** (1918, Rapp & Rapp, Balaban & Katz's first) and the Riviera Building, its shops and flats, at
  Racine, Broadway and Lawrence, from photographs of 1923 (Chicago Architectural Photographing Co.), 1924, 1925, 1942
  and February 1951 (Cinema Treasures) and 2025 (Wikimedia Commons), and OpenStreetMap's outlines (ways 210383429,
  210382267 and 210382263):
  - *The stage house* on Lawrence, a tall brick block with pilaster strips and its water tank on the roof (1923), the
    blank north wall with a door and the Uptown Theater's billboard (February 1951); *the auditorium* behind it running
    south under a gable, the balcony's exits with fire escapes on the west.
  - *The Riviera Building* at the corner: three storeys of red brick with cream bands, Chicago windows, shops under
    signboards (PETER PAN on one, from the photographs of 1942 and 1957), a cornice with modillions and a parapet with
    finials, its Racine front bending out where Racine meets Broadway.
  - *The entrance* on Racine south of it: the frontispiece of brick and cream terra cotta, the great arched window, quoins
    and a curved parapet with urns, and under it the marquee of about 1940 with the B&K crest and RIVIERA in lights (TWO
    FIRST RUN FEATURES and B AND K AIR CONDITIONED, the slogans of the 1942 photograph; 2 BIG FEATURES on its ends), the
    doors and poster cases.
  - *After dark* the marquee's bulbs and boards, the lobby's arched window and the shops light, and the flats one by one.
    No vertical sign: the one of the 1920s is gone in the 1942 photograph.
  - The record now stands on the theatre's own plan (4746-4760 N. Racine, 41.96873, -87.66010; it was 41.9685, -87.6599):
    its ground is four boxes over about 50 x 46 m (the stage house, the auditorium, the Riviera Building, the entrance)
    where it was one of 36 x 50 m and the stage's 30 x 14 m about 25 m farther south-east. The scene is to be built
    again for the buildings it clears: those on the old ground south of the theatre (the Keane building on
    OpenStreetMap) come back; none stands on the new.
  - ESTIMATED: the heights (the stage house 22 m, the tank to 29 m, the auditorium 17.5 m to its eaves and 21 m to its
    ridge, the frontispiece about 20 m, the Riviera Building 13.6 m), the stage's depth (11.5 m), the tank's size. ASSUMED:
    the auditorium's gabled roof and its west wall; the fire escapes; the marquee's texts in 1950.
- The bank's and the Riviera's name boards move to their new tops (53.5 m and 29 m, the Riviera's over its new middle),
  the Aragon's down to 24.7 m.

## The Loyola campus modelled (0.2.44)

- **Eight buildings of the Loyola University campus and of Mundelein College beside it**, as they stood about 1950,
  modelled in full in place of their stacks of boxes: the four that were landmarks already (Mundelein College's
  'Skyscraper', Cudahy Science Hall, Madonna della Strada Chapel) and five new records (`data/prominent.json`): Dumbach
  Hall (Loyola Academy), the Elizabeth M. Cudahy Memorial Library, the Alumni Gymnasium, the Administration Building and
  Jesuit Residence, and the Wheeler house (Mundelein College's library, today Piper Hall). Nothing in them is later than
  1950: the library's wrap-around addition of 1969 is left out; the gymnasium (gone 2011) and the Jesuit residence (gone
  2008) stand as they were.
  - A record's `campus` particulars (`style`, `rot_deg` the plan's turn from the map's east, `centre_offset_m`) make it one
    tier of the new shape `campus` (`TIER_CAMPUS`; `tools/build_skyline.py`, `SKYLINE_CAMPUS`), which `src/loyola.cpp`
    fills with that building's model; the record's own tiers stay for the scene (what they clear) and the name boards.
  - **Mundelein College 'Skyscraper'** (Nairne W. Fisher, 1930-31): fourteen storeys of grey Indiana limestone on its
    T-shaped plan, the slab of seven storeys on Sheridan Road stepping back above the seventh and tenth floors to a
    notched parapet and a metal hip roof at 198 ft; the front sunk between slender piers, the doors between the two
    archangels on fluted columns, the four-storey wing behind with the gymnasium and the auditorium; its lawn to Sheridan
    Road as its grounds. Sourced: the Landmarks Commission's report (heights, storeys, setbacks, materials, the angels).
  - **Cudahy Science Hall** (Paul V. Hyland, 1910-12): three storeys of red-brown brick on a rusticated stone basement,
    buff trim, red tile roofs, shaped Mission gables on the wings, the observatory tower over the east door with its
    arched windows, curved parapets, drum and green copper dome; SCIENTIAE ET RELIGIONI over the door.
  - **Dumbach Hall** (1908-09): Mission style in red-brown brick and buff stone, shaped gables on the south pavilion and
    in the middle of the Kenmore Avenue front, round-arched paired windows in the top storey, the hipped north pavilion,
    porches with tiled roofs.
  - **The Cudahy Memorial Library** (Andrew N. Rebori, 1929-30): the reading room's tall round-arched windows between
    fluted pilasters, the disciplines' names round its frieze (PHILOSOPHIA, RELIGIO, LITTERAE, SCIENTIA), the podium in
    front with the bronze door and the great round window, the tower at the west end inscribed A.M.D.G. with its sundial
    and open belfry; the reading room's size (101 x 44 x 40 ft) is Loyola's archives'.
  - **The Alumni Gymnasium** (Hyland, 1923-24): the long hall beside the 'L' in bays of tall arched windows, its front
    block with shaped parapets, a terra cotta frontispiece and herringbone panels (the architect's rendering of 1923 and
    a photograph of 1963); outline and bearing measured on the 1938-39 air photograph.
  - **The Administration Building and Jesuit Residence** (Hyland, 1922): a range of dark red brick and cream terra cotta
    facing the lake, end and middle pavilions under shaped Spanish gables with crosses, the door up a double stair.
  - **The Wheeler house** (William Carbys Zimmerman, 1909): a Prairie box of rough white marble under a green tile hip roof
    on wide eaves, a portico of two columns, tall chimneys; Mundelein College's library from 1934.
  - Lit at night: a share of the windows, more where people lived (the Jesuits' rooms, the sisters' floors at the top of
    Mundelein) than in the classrooms.
- **Madonna della Strada Chapel** (Andrew Rebori, 1938-39) in the church model (`src/church.cpp`) as a style of its own,
  `deco` (`CH_DECO`, with the top `cross` and the altar `fresco`; `data/churches.json`, five new particulars at the end
  of `SkyChurchModel`): the podium round it, wider behind and ending in a lower terrace with the zig-zag edge of the
  Landmarks report, rounded bastions where it narrows; the nave of seven bays of tall round-arched stained-glass windows
  between fluted pilasters under a frieze of Jesuits' names and a parapet, a low red tile roof; a wider bay at the front
  with a roundel over the side doors; the front block towards the lake with its rose window deep in a round recess,
  MADONNA DELLA STRADA round the ring and the Evangelists' symbols on it, the portal of pink granite and bronze doors
  under a stepped canopy, diamonds up the front, a bellcote; the apse of eight round arches telescoping down to the
  screen wall with glass block between them; the screen with its raised cross, a ring behind its head and three rows of
  glass block either side, fluted piers with little tiled caps; the bell tower off the north side, fluted east and west,
  chevrons pierced north and south, a stone cross. Inside, seen through the windows within 1 km: low aisles behind
  square arcades, a Station under each window, the barrel vault, the telescoping arches, Melville Steinfels's painting of
  the Coronation of the Virgin over the altar (1947; as blocks of colour), the altar, pews, the gallery. The stained glass
  and the glass block glow after dark. It rang no bells until 2014 (`"bells": false` keeps it out of the bells' list).
  - Its plan was redrawn from the OpenStreetMap outline (way 210395830, 55.7 m from the terrace's teeth to the front
    steps) and The Loyolan's photograph of 1964 from the top of Mundelein College: the screen stands at the west end on the
    zig-zag podium, the apse is 7.4 m deep, the nave 31 m, the front block 6 m; the tower's foot is the outline's bay on
    the north side, three-fifths of the way back from the front (the Landmarks report says three-quarters).
- Sources: Loyola University Chicago's archives (the Lake Shore campus's academic and former buildings, the Cudahy
  Library's history and its 1930 construction photographs) and its special collections (the gymnasium's and the Jesuit
  residence's rendering and photographs); Loyola's Jesuit heritage and campus ministry pages (Dumbach Hall, Cudahy Science
  Hall, the chapel, its mural); the Commission on Chicago Landmarks' designation reports for the Mundelein College
  Skyscraper and Madonna della Strada Chapel (archive.org); Wikipedia (Mundelein College, the chapel, the Alumni Gym);
  Wikimedia Commons photographs; The Loyolan of 1964; the ISGS air photographs of Cook County, 1938-39; OpenStreetMap
  outlines.
- ESTIMATED from photographs, proportioned to the outlines (no drawings were found): every height but Mundelein's 198 ft
  and the library's reading room (for the chapel: the podium 4.1 m, the windows 4.3-10.1 m, the walls 12.3 m, the ridge
  14.7 m, the screen 13.6 m, the front 16.6 m, the tower 31.5 m and its cross to 36 m), the bays' spacing, the windows'
  sizes, the setbacks' plans. ASSUMED: the faces no photograph shows (the backs of the Jesuit residence and the
  gymnasium, the library's west and stack wings and its east end as they were in 1930, the Wheeler house's service wing);
  the chapel's frieze names other than LOYOLA and XAVIER, the Evangelists' figures (blocks in outline) and its inside;
  Dumbach Hall's architect (Hyland in the archives, James J. Egan in the Jesuit heritage pages).
- The scene is to be made again for these records: their ground tiers clear the generic houses that stood in for them
  (two apartments under the Jesuit residence, the generic Dumbach Hall) and Mundelein's grounds clear the stand-ins on its
  lawn. Still in the scene and probably later than 1950 (no year in their records; kept for a roof on the 1938 photograph,
  or with no reason given): the twelve-storey Mertz Hall north of the gymnasium and the five-storey Quinlan Life Sciences
  Center beside Mundelein, worth a look when the scene is made again.
- **Two later buildings left out.** Loyola's Mertz Hall (a residence hall of 1968) and its Quinlan Life Sciences Center (2012)
  carry no assessor's year (a university's own buildings are not on the roll); the first was taken for a roof on the 1938
  photograph and the second for the built-up district, so both stood in the scene. They are now left out by name
  (`BUILDINGS_NOT_IN_1950` in tools/build_scene.py). The scene is rebuilt for the new landmarks' grounds, so every tree's
  variant and the parks' trees are shuffled again.

## No railing along the 'L' (0.2.44)

- **No railing or walk along the 'L'.** The project owner saw from photographs that the 'L' had no railing and no walk
  along its tracks where the model drew them, and period photographs bear it out: between stations the four-track
  North Side structure ends a little past the outer rail with nothing at its edge (looking north from Wellington, 1967:
  https://www.chicago-l.org/operations/lines/images/NorthMain/ROW%40Wellington01.jpg), and the embankment's walls stop at
  a bare coping at track height (north from Loyola's platform, 21 June 1953:
  https://www.chicago-l.org/stations/images/Howard/loyola08.jpg; the walls "extend up to track height", HAER IL-1197-B).
  Taken out: the pipe railing on the retaining walls' coping (`retaining_walls`), the plank walk and timber railing outside
  the outer tracks of the 'L''s steel structure (the Loop, the North and South Side 'L'; `build_fixtures`), and the plank
  walk beside side tracks on steel (`build_branches`). The North Shore's own steel north of Howard (the Skokie Valley
  Route's viaduct over the North Shore Channel, 18.68 mi) keeps its walk and railing, as before. Kept, because photographs do show
  one there: the walk and railing outside the west track about the subway's two inclines (south of Armitage, mid-1950s:
  https://www.chicago-l.org/operations/lines/images/NorthMain/ROW%40Armitage01.jpg; 16th Street, 1968:
  https://www.chicago-l.org/trains/gallery/images/6000/cta6000s%4016th.jpg); how far it ran is ASSUMED (`incline_walk`).
  Station platforms keep their railings.

## The Evanston line, Howard to Linden (0.2.45)

A second line in the same engine: the main line from the Loop to Howard, then the Evanston 'L' to Linden Avenue,
Wilmette (`LINE_EVANSTON`, `src/line.cpp`). The line is put together when the game starts from the main line's data
before Howard and the Evanston segment's after it (route, ground grid, scene by sections), so nothing south of Howard
is built twice.

- Track: OpenStreetMap's two Evanston tracks (ODbL, fetched through the OSM API, 2026-12-18), joined to the main line's
  northbound track 100 m north of Howard by a 220 m curve; the profile from USGS 3DEP (public domain) under the fill,
  with 5.3 m over the streets the embankment bridges and no grade over 1.8 per cent (`tools/build_line.py`).
- Stations: South Boulevard, Main, Dempster, Davis, Foster, Noyes, Central, Isabella and Linden, as 'L' stops; island
  platforms where the tracks part (South Boulevard, Foster, Noyes, Central, Linden).
- Power: third rail to just north of South Boulevard ("trolley poles were raised and lowered at the South Blvd. stop",
  chicago-l.org, Evanston route; the wire stayed until 1973), then overhead wire to Isabella, and third rail again into
  Linden: Wilmette "began to use third rail in 1913 and trains made the transition at Isabella", changing to wire about
  1957 (chicago-l.org, Isabella station). Each change 30 to 60 m past its station is ASSUMED.
- Buildings: OpenStreetMap's outlines, and Microsoft's where OpenStreetMap has none (31,471 added within the
  corridor's box; `tools/msbf_fill.py`), both dated by the Cook County assessor's records (46,091 parcels from
  Rogers Park to Wilmette) and kept or dropped as on the main line: 8,214 kept within 650 m of the track.
- Bridges: the rails at least 5.6 m over the lowest point of the street under each (5.3 m on the main line's embankment;
  the street as drawn stands up to a metre above the data's lowest point).
- The start screen: choosing the CTA Evanston Express starts the simulator on this line (the page loads the program afresh
  on it), with its own maps (`web/map_route_evanston.png`, `web/map_line_evanston.png`, `"lines"` in `web/maps.json`,
  `tools/build_maps.py` with LINE=evanston).
- The CTA's services on it, as from 31 July 1949: "Linden-Howard during non-rush hours, Linden-Loop during rush"
  (chicago-l.org, Evanston route). The Evanston Express runs in the rush hours from Linden, calling at every station to
  Howard (ASSUMED: its stops north of Howard are not listed) and then as on the main line; outside them a shuttle runs
  Linden to Howard and back, turning at Howard on the southbound track (`tools/build_cta_paths.py` with LINE=evanston,
  `src/gen/cta_paths_evanston.cpp`). Two crossovers between the line's own tracks, 70 m long, are ASSUMED (as at any
  terminal; no plan of 1950 found): north of Howard, by which the shuttle crosses back to its own track, and south of
  Linden.
- Cars: in 1950 the line was worked by wooden cars, the articulated 5001-5004 on the shuttle from July 1949; the
  4000-series came about 1957 (chicago-l.org). The model's CTA trains are 4000s here as on the main line: a stand-in.
  Under the wire each car's trailing trolley pole is up.
- The North Shore's own timetable trains run on this line as on the main line from Roosevelt Road to Howard
  (`src/gen/timetable_evanston.cpp`, `tools/build_timetable.py` with LINE=evanston), where the line leaves theirs: there
  every run ends for now. Their Shore Line trains on through Evanston (calling at Church Street, Foster, Noyes and
  Central) come with the Shore Line north of Linden, so that they have their own way on past the CTA's terminal.
- Not yet done: the stations' own buildings, the landmarks, the Shore Line beyond Linden.

## The Evanston line's stations (0.2.46)

The station buildings of the Evanston 'L', Howard to Linden, as they stood in June 1950, modelled by `src/ev_stations.cpp` in
place of the stand-in 'L' station houses and canopies of `build_stations` (sim.cpp), on the Evanston line only. Each house is
a mesh of its own: whole within 1.2 km, with its rooms seen through its glass (drawn with indoor light), as its masses beyond;
the canopies, stairs and stair houses on the platforms go into the stations' mesh with the rest. Sources: each station's page and
its photographs on chicago-l.org (Graham Garfield; the CTA's photographs of 29 May and 1 July 1931 at South Boulevard, of
Central's booths in 1958, of Davis, Foster and Noyes in 1957-59, of Linden in 1917, 1974, 1985 and 1993; photographs of
2001-05), OpenStreetMap's outlines, platforms and bridges (fetched 2026-12-19), and the ISGS air photograph of Cook County of
1938-39. No plan or drawing of any of them was found: every size not on the map is ESTIMATED from the photographs.

- **South Boulevard** (opened 1 July 1931; Arthur U. Gerber). "The front elevation combines elements of Doric and Beaux-Arts
  designs, executed in off-white terra cotta. Trademark Gerber details include the laurel-framed cartouches, a pair of Greek
  Revival Doric columns framing the entrance, gloved lights and the words "Rapid Transit" above the door"; inside "terrazzo
  flooring and "art marble" and plaster walls ... a decorative Prairie School-influenced wooden ticket agent's booth in the
  middle ... a few railings for fare control"; "The platform is of the island variety ... metal columns down the center line
  which split into gently-curving gull wing-shaped roof supports, supporting a wooden canopy roof. The stairs are sheltered by
  wooden enclosures with swinging doors" (chicago-l.org). The house stands under the tracks north of South Boulevard, its
  front on the street, its sides "brick and glass paneled" (photographs of 1931 and 2002). Its place: the bridge OpenStreetMap
  draws over street and house (way 149598124, 50 m), between the embankment's walls: 29 m from the street's north walk to the
  north abutment, 14.4 m across. The front: corner piers in courses on a dark granite base, the blank shields in their frames
  with laurel garlands slung beneath and drops either side, two fluted Doric columns before a recessed entrance of brass-framed
  glass doors under transoms, RAPID TRANSIT in dark letters in the frieze, dentils and a cornice; a globe on an arm on each pier
  and two hanging in the entrance, lit after dark. Within: the hall with the booth, the railings, a newsstand, globes on stems,
  the stairs' doorways at the back. On the platform: the 1931 canopy over 84 m, two stair houses (dark green boards, windows,
  a lamp over the door), the name on boards hung from the canopy's edges.
- **Central Street** (rebuilt 1931; Gerber): "On the street elevation, two retail spaces were provided on either side of the
  entrance. Inside, these flanked the corridor that led to the fare controls ... multiple agent's booths to serve the large
  crowds ... at Northwestern University's nearby Dyche Stadium"; "an auxiliary exit on the north side of Central Street ... a
  line of small ticket agent's booths"; "one island between the two tracks and an additional side platform to the west of the
  inbound track" for southbound North Shore riders, its "supports lined the back of the platform and simply arched out over the
  platform" (chicago-l.org; the booths lettered FARE TO CITY, 1958; the side platform's footings, 2004; its form at Noyes,
  1957). The house on OpenStreetMap's outline (way 1461906172), its front at a slant along Central Street; buff terra cotta, red
  brick sides; the corridor between the shops to the four booths and the passage TO TRAINS; shops with counters and shelves.
  The canopy on OpenStreetMap's roof (way 1461906167, 134 m); stair houses over the stairs from the house and at the north end;
  the North Shore's side platform with its windbreak of boards and windows.
- **Linden Avenue**, Wilmette (1913; the wings 1917 by chicago-l.org's account, 1921 by another: they stood in 1950 either way;
  Gerber): "a small, box-shaped Bungaloid/Prairie School structure with stucco walls and exposed half-timbering and heavy angled
  brackets. The brackets featured globed light fixtures ... tall, narrow windows in bands ... the low-pitched "wings" were added
  to each side ... The "wings" originally had flat roofs ... The rear of the station house emptied onto an island platform ... a
  canopy with wooden center posts and angled brackets" (chicago-l.org). Its plan from OpenStreetMap (way 182569314, the house as
  it stands: 16.6 m long, 11.6 m across the wings): the main block under a low hipped roof on brackets with globes, the wings
  either side, the passage to the platform behind; a potbelly stove within ("into the 1960s"); USE RAPID TRANSIT over the doors
  (photographs of 1985 and 1993). The canopy on cream posts with braces (photographs of 1974). A bumping post at the end of each
  track.
  - *Where it stands.* The model's track at Linden is today's, laid in 1993 east of the terminal of 1950: in the 1938 air
    photograph the yard's tracks run up to the house at the corner of Linden Avenue and 4th Street, which stands there still,
    turned 45 degrees to the streets. The house is drawn at the head of the model's island platform, as it stood to its own,
    turned to the model's line: about 70 m east-south-east of its true place. The scene's building at the true place (the house
    itself, a store in the scene) is left out (below).
  - The track and its third rail now stop at the end of the line (they ran on to the end of the last section, 200 m past
    Linden), and an island platform stops 3 m short of the end of its tracks (Linden's ran 80 m past them).
- **Main Street, Dempster Street** (1909-10) and **Davis Street** (1910, pulled down in 1978): "a ground level station house
  constructed of dark brick ... quoins on the corners, hipped roof, formal five bay symmetry, 6/1 double-hung multipaned
  windows, and multipaned transoms over the doors ... The rear of the station house opens onto a small open area which leads to
  a concrete tunnel beneath the tracks ... Stairs to the each of the side platforms are on either side of the embankment";
  Davis's "closely resembled the stations at Main and Dempster, but with a flat roof and slightly recessed into the embankment"
  (chicago-l.org; Main and Dempster as they stand; Davis in 1957, with gooseneck lamps over its cornice and open steel stairs
  along the wall). Main and Dempster on their OpenStreetMap outlines (ways 156572215, 199233854); Davis's place is ESTIMATED
  where today's stairs come down. The tunnels' portals in the walls and a stair up each side: ASSUMED in place and form. The
  model's track has a 55 m bridge at Davis (today's passage under the tracks, 1994); its walls are drawn across it, the
  embankment of 1910 being solid there.
- **Foster and Noyes Streets** (1931): "temporary" wooden station houses under the tracks, "a very rudimentary wood-frame
  structure clad in wood panelling, with an enclosed corridor leading from the rear to the stairs up to the platform" (Foster,
  1957); Noyes's under the viaduct north of the street (1959). Each with its name over the door, a lamp, a telephone booth
  before it; the 1931 island canopy, a stair house, the North Shore's side platform.
- **Isabella Street** is not modelled: the stand-in platforms there straddle the street's grade crossing, and the frame house
  of about 1926 stood "atop of the south end of the southbound platform near the street", which needs the station's place in
  the scene settled first.
- **The bridges.** The model's bridges over the houses carry the rails 5.6 m over the street at South Boulevard and 4.9 m at
  Central, where the street is drawn 0.75 m over the ground under the bridge (the girder there is posted 13 ft 9 in, about 5.7 m
  rail to street in fact), and their girders reach 2.0 m under the rails. The houses' walls rise to a metre under the rails, the
  girders bearing on them, their rooms' ceilings under the girders; no pier stands under a house or on the walk before its door
  (`ev_no_pier`, world.cpp). The fronts are 4.5 m high at South Boulevard and 3.8 m at Central (about 4.5 m in fact).
- **Not settled:** the model's track at Davis still carries its 55 m bridge's girders, which in 1950 were not there; Linden's
  terminal tracks of 1950 (50-60 m west of the model's) are not drawn.
- **The scene.** Two buildings of the scene stand where a house is drawn and are left out at run time (`ev_clears`): Microsoft's
  footprint 9000020674 (today's Main Street station house, as a two-storey house) and OpenStreetMap way 182569314 (Linden's
  house at its true place, as a store). They should go from `data/evanston_buildings.csv` when the scene is next made, with
  anything else whose middle falls in a house's ground.
- ESTIMATED from the photographs: every size and height, the piers' and bays' widths, the cartouches, the columns, the windows'
  and doors' sizes, the canopies' lengths and heights (3.0 m in the valley, 3.4 m at the eaves; columns 20 ft apart), the stair
  houses' size, the wooden houses' size. ASSUMED: the colours (the 1931 steel dark green, the canopies' boards weathered wood,
  Linden's stucco ochre and its roof red-brown shingle, the frame houses' boards dark), the rooms within and their furniture, the
  side windows' number, the stair houses' and stairs' places, the name boards (dark with cream letters) and their places, Linden's
  wings still flat-roofed in 1950 (the roof was later carried over them; no date found), Central's auxiliary exit drawn in the
  bridge's north abutment (it stood under steel north of the street, which the model's bridge does not reach).

## Landmarks along the Evanston line (0.2.46)

Five landmarks seen from the Evanston 'L', modelled as they stood in June 1950 by `src/evanston.cpp`
(`evanston_model`, which `skyline_build` calls for the model kinds from `MODEL_DYCHE` on: `dyche`, `bahai`,
`calvary_gate`, `calvary_station` and `orrington` in `tools/build_skyline.py`). Their records are in
`data/prominent.json`; as for the Uptown and Loyola models, each record's tiers say what its ground clears and where its
name board stands, and its `"model"` places the drawing. Triangles close to and far off: Dyche Stadium 32,800 and 1,270;
the Baha'i House of Worship 25,800 and 3,600; the Calvary gate 610 and 240; the Calvary station house 170 and 100; the
Hotel Orrington 22,400 and 2,450. Their tiers and grounds clear the generic buildings under them only when the Evanston
scene is built again (`tools/build_scene.py`, not yet run for them): until then today's outlines stand inside the
stadium (McGaw Hall of 1952, the fieldhouse, the football building of 1997 and the stands' own outlines), at the temple
(its outline as a block, the Welcome Center) and in the hotel's place, with the parking lots beside them.

- **Dyche Stadium** (1926-27, James Gamble Rogers, with Gavin Hadden, engineer; Ryan Field from 1997, demolished 2024),
  Central Street at Ashland Avenue, 460 m west of the line between Central and Isabella. Sources: the Historic Illinois
  Building Survey's record HIBS CK-2024-2 (2024: dimensions, history, historic photographs of about 1927 to 1975), the
  plans, elevations and section in The American Architect of 5 January 1928 (reproduced in it), the 1938-39 air
  photographs of Cook County (ISGS, `IL_Cook_1938_39`), Wikipedia (Ryan Field (1926)) and the stadium's outline on
  OpenStreetMap before its demolition (way 187094647, history).
  - *The west (home) grandstand*: 702 ft along its outer wall, 82 ft high at the centre line, 17 bays (HIBS); the outer
    wall an arc of tall round-arched openings between plain piers, a stringcourse over them, a square opening to each bay
    of the upper wall and the coping falling towards the ends; the lower deck and the upper deck over the concourse,
    their rows stepped, the upper deck's fascia and soffit, vomitories, the front wall at the track; flagpoles on the
    piers; the press box glazed on three sides on the top of the upper deck at the centre.
  - *The ramp towers* at its ends: 97 ft, 73 by 37.5 ft, eight storeys (HIBS): end bays standing up to stepped parapets
    with shields, an arcade of six small arches between them, a two-storey arched opening on the outer face, windows.
  - *The east grandstand*: one deck, 368 ft along its outer wall, 48 ft high, 13 bays (HIBS).
  - *The steel stands of 1949*: the horseshoe round the south end and seats north of the east grandstand (HIBS: 178 and
    258 ft round their outer edges; 117 by 93 ft).
  - *The field*: the cinder track round the gridiron, its straightaway along the west side into the open north end, the
    goal posts on the end lines; a sign NORTHWESTERN UNIVERSITY / DYCHE STADIUM facing Central Street.
  - *After dark*: no lights. The stadium had no permanent lights until long after 1950 (temporary ones for night games in
    1943 and 1944 only, HIBS).
  - ESTIMATED: the plans of the grandstands' arcs, fitted to the 1938-39 air photograph; every height not cited (the
    decks' rakes, the stringcourse 12.6 m, the upper deck's last row 25 m at the centre line, the towers' storeys); the
    press box's size and form in 1950; the steel stands' layout (photographs of about 1953 and 1975); the ground of 1950,
    1.65 m over today's at the field (the field was lowered about 5 ft in 1997; 3DEP shows today's bowl). ASSUMED: the
    north-east steel seats standing by June 1950 (built for the 1949 season); the sign (seen in a photograph of about
    1953); the stands' insides as seen from the field, simplified.
- **The Baha'i House of Worship**, Wilmette (Louis Bourgeois; the superstructure 1931, its concrete ornament by John J.
  Earley's studio, the exterior finished in January 1943; dedicated 2 May 1953), Sheridan Road at Linden Avenue, 540 m
  east of Linden station. Sources: Wikipedia and Bahaipedia; the Baha'i archives' photographs on bahai.media (the temple
  in 1943, in 1946 from the air, in July 1950, at night in the winter of 1949-50, a 45-foot pylon); Shaw, Metz &
  Dolio's section of 1945 (bahai.media); OpenStreetMap's outline (way 369160462).
  - The nine-sided temple of white concrete: the platform and its eighteen steps all round; the main storey of nine faces,
    each a door under a round-headed traceried window between its spandrels of lace, a cornice and a terrace; the nine
    main pylons (45 ft from the floor, cited) at its corners; the gallery storey's faces, each a traceried round-headed
    window, a scalloped cornice and its pylons with swelling feet; the clerestory drum of windows between rib feet; the
    dome, its nine ribs meeting at the top and its lace in rows. No gardens: the grounds were still open lawn in 1950.
  - *After dark* the crown of the dome lit from within and the clerestory's windows (the photograph of the winter of
    1949-50); the floodlighting came in 1969.
  - ESTIMATED: the heights, from the section of 1945 scaled by the 138 ft cited from the floor to the dome's ceiling (the
    main floor 3.6 m over the ground, the main cornice 10.4 m over the floor, the gallery's 25.4 m, the dome's springing
    31 m and its top 50.5 m: the record's top is 56 m over the ground; the 191 ft (58.2 m) usually given reaches from the
    floor of Foundation Hall below); the steps' rise; the windows' and the openings' sizes; the ornament, simplified to
    rows of cells and diamonds of the same scale.
- **The gate of Calvary Cemetery** (James J. Egan), Chicago Avenue opposite Hull Terrace, 31 m east of the track, and
  across the street **the Calvary station house** of 1909, set into the embankment's face, closed in 1931 and boarded
  until it came down in 1995. Sources: photographs of the gate of 2018 (raddoc1947.com), Wikipedia (Calvary Cemetery
  (Evanston, Illinois)), OpenStreetMap (node 9401023597, the gate; node 14190113680, the station), chicago-l.org
  (Calvary station).
  - The gate: buff limestone, Gothic: a pointed carriage arch under a steep gable with a sculptured panel, a bellcote with
    a spire and a cross over the apex; buttresses either side to gabled pinnacles; a lower wing either side with a pointed
    arch for those on foot and a little gable with a quatrefoil; pinnacled piers at the ends; iron gates.
  - The station house: dark brick, limestone quoins, a symmetrical front of three bays (a door with its transom between
    two windows), all boarded; a stone cornice and parapet, a flat roof, only its front and a few feet of its sides
    standing out of the fill (chicago-l.org's description).
  - ESTIMATED: every size of the gate (from the 2018 photographs, scaled by the iron gates and the carriage arch: 19.5 m
    along the street, the gable's apex 12.2 m, the cross 17.6 m), and the station house's (10.5 m wide, its parapet 5 m
    over the street, a little over the rails). ASSUMED: the gate's date, about 1890 (the cemetery dates from 1859, Egan
    practised from the 1870s) and so standing in 1950; the station house's proportions and details: no photograph of it
    was found.
- **The Hotel Orrington** (Victor C. Carlson, opened September 1923, 300 rooms; an addition of eight storeys and 98 rooms
  announced in April 1924), 1710 Orrington Avenue, Church Street to Clark Street, 240 m east of the line at Davis: the
  tallest building of downtown Evanston in 1950. Sources: the hotel's booklet of 1924 with its photographs by day and by
  night, and the Chicago Tribune of 21 January 1923 and 6 April 1924 as quoted, on the blog Under Every Tombstone (June
  2019); SkyscraperPage (ten floors); OpenStreetMap's outline (way 42706486, a wedge 15 m wide on Church Street and 47 m
  on Clark Street along the slant of Orrington Avenue).
  - A range of ten storeys, 100 m along Orrington Avenue and 15 m deep: dark red-brown brick on a limestone ground storey
    of round-headed windows (the shops and the lobby), stone sills, a stone cornice and a balustrade with urns at the
    corners; in the middle of the front a pavilion of five bays standing a little out, its top two storeys and an attic
    over the cornice in light terra cotta, the attic's round-headed windows under a hipped roof, a square cupola with a
    copper dome and a flagpole; a canopy over the door.
  - *After dark* the rooms' windows (about half lit), the ground storey and the cupola's lantern (lit in the booklet's
    night photograph).
  - ESTIMATED: the heights (the ground storey 5.6 m, nine floors of 3.05 m, the roof 33 m, the balustrade 34.2 m, the
    attic to 37.5 m, the cupola's dome to 46.3 m), the windows' spacing, the pavilion's width. ASSUMED: the wing of 1924
    along Clark Street (eight storeys) and a block of two storeys between the front range and the alley (no photograph of
    the hotel's back or north end was found); the canopy's place; the cupola's dome of copper; the base's shop fronts as a
    row of round-headed windows.
- Considered and not modelled: the other tall blocks downtown (the Carlson Building on Church Street, the Hahn
  Building) for want of sources for their form in 1950 (they stay generic buildings); St. Mary's, the First Presbyterian
  Church and St. Nicholas (for the church model, later); Northwestern's Technological Institute and Deering Library,
  630 and 770 m east of the line beyond the campus's trees (not examined further).

## No pole line along the 'L' south of Howard (0.2.46)

The wooden pole line drawn along the left of every third-rail stretch (poles every 40 m, two crossarms, eight wires) is
taken off the 'L' south of Howard Street, on both lines (`poleAt` in `build_fixtures`, src/world.cpp: none where
s < `ROUTE_HOWARD`). Period photographs show none on the steel structure, and on the embankment what stood along the
west side was something else. HAER IL-1197 was not read (loc.gov refuses automated fetches).

- **The steel structure: none.** Between stations the structure carries its tracks and signals and nothing at its edges;
  the only poles in view stand in the alleys and yards beside it. North Side: south of Armitage, mid-1950s
  (https://www.chicago-l.org/operations/lines/images/NorthMain/ROW%40Armitage01.jpg); Armitage, 1 June 1956
  (https://www.chicago-l.org/trains/gallery/images/6000/cta6000s%26wood%40Armitage.jpg); North Shore Silverliners near
  Webster, 1962 (https://www.chicago-l.org/trains/gallery/images/interurbans/northshore/cnsm251.jpg); nearing Belmont,
  August 1966, a utility pole beside the structure (https://www.chicago-l.org/trains/gallery/images/6000/cta6056.jpg);
  north from Wellington, 1967, poles behind the structure on the west
  (https://www.chicago-l.org/operations/lines/images/NorthMain/ROW%40Wellington01.jpg); Chicago Avenue, May 1964
  (https://www.chicago-l.org/trains/gallery/images/5000/cta5001d.jpg); the Wells Street bridge, April 1965
  (https://www.chicago-l.org/trains/gallery/images/6000/cta6000s_4000s.jpg). South Side: 30th Street, October 1968, the
  structure side on (https://www.chicago-l.org/trains/gallery/images/6000/cta6000s10.jpg); 16th Street, June 1968
  (https://www.chicago-l.org/trains/gallery/images/6000/cta6000s%4016th.jpg). The Loop: Tower 18, 16 August 1950
  (https://www.chicago-l.org/operations/towers/images/tower18b.jpg); Tower 12, June 1964
  (https://www.chicago-l.org/trains/gallery/images/4000/cta4365.jpg); Randolph/Wabash from the street, 1967
  (https://www.chicago-l.org/stations/images/Loop/randolph-wabash08.jpg).
- **The embankment, Leland Avenue to Howard: the freight wire's poles, not a pole line.** The 'L' carried freight,
  in cars handed over by the Milwaukee Road at the Buena interchange yard (whose lead joined the main line at Leland
  Avenue), to customers such as the Lill Coal Company at Berwyn, behind electric locomotives under a trolley wire over
  Track 1, the west, southbound express track, still live in June 1968
  (https://www.chicago-l.org/stations/wilson.html, the freight lead and cta4427@Wilson.jpg;
  https://www.chicago-l.org/stations/lawrence.html, cta1743.jpg: "The overhead wires are used by freight-carrying 'L'
  trains"). Photographs show it on lattice steel poles along the west edge of the fill, each with a bracket arm
  reaching over Track 1 to a messenger and contact wire, and a short crossarm near its top with a feeder or two: north
  of Loyola, 21 June 1953, a line car "servicing the overhead wire on Track 1"
  (https://www.chicago-l.org/stations/images/Howard/loyola08.jpg); Loyola Avenue, about 1952-53
  (https://www.chicago-l.org/stations/images/Howard/loyola07.jpg); Lawrence, June 1957
  (https://www.chicago-l.org/trains/gallery/images/wood/cta1743.jpg); near Touhy, 14 April 1957
  (https://chicago-l.org/trains/gallery/images/interurbans/northshore/cnsm711.jpg); Berwyn, 15 September 1969
  (https://www.chicago-l.org/trains/gallery/images/4000/cta4271d.jpg). Over a street a single slim pole stands on the
  viaduct's west face: Argyle, 1940s, "the catenary pole on the viaduct and wire over Track 1"
  (https://www.chicago-l.org/stations/images/Howard/argyle02.jpg); Berwyn (then Edgewater Beach)
  (https://www.chicago-l.org/stations/images/Howard/berwyn01.jpg). None of them shows a wooden pole line with two
  crossarms; the one such pole in these views (Berwyn, 1969) stands at the coal yard beside the embankment.
  **Not drawn yet:** the freight wire over Track 1, Leland to Howard, on its steel poles (spacing, arm and the wire's
  two ends ASSUMED when it is made); nor the overhead over the Evanston tracks at Howard station
  (https://www.chicago-l.org/stations/howard.html, howard15.jpg: "poles sticking out of the platform canopies supported
  overhead catenary").
- **Kept: the Evanston 'L' north of Howard, and the North Shore's own line.** In 1950 the Evanston line's trolley wire
  ran all the way to Howard; third rail replaced it between Howard and South Boulevard only on 6 July 1963
  (https://www.chicago-l.org/stations/south_blvd.html). The wire hung from span wires between wooden poles with
  crossarms either side of the embankment (north from South Boulevard, 10 September 1963:
  https://www.chicago-l.org/operations/lines/images/Evanston/ROW@SouthBlvdTeamTrk01.jpg; Dempster, early 1950s:
  https://www.chicago-l.org/trains/gallery/images/wood/cta1029.jpg; Main, 1973:
  https://www.chicago-l.org/trains/gallery/images/4000/cta4000s09.jpg), so the pole line stays there, on the left, as
  a stand-in. **To be put right separately:** the line's power data (`power` in tools/build_line.py) gives third rail
  from Howard to South Boulevard, the arrangement of 1963-73; with the wire from Howard, as in 1950, the wire's own
  poles replace the pole line there. North of Isabella (Wilmette, at grade, third rail from 1913 to about 1957:
  https://www.chicago-l.org/stations/isabella.html) no photograph of those years was found; the pole line is left as
  it was. The North Shore's own third-rail stretch from Howard to East Prairie Road is left as it was (below).
- **Nothing hangs on it:** no feeder, signal or telephone wire of the model ends at the pole line; the third rail's
  feeders at the change to the trolley wire come down the wire's own first poles.
- **The Skokie Valley Route, Howard to East Prairie Road (looked at, not changed).** The line runs in an open cut from
  Howard, rises onto fill at Dodge Avenue, crosses the C&NW, the North Shore Channel and McCormick Boulevard on bridges
  and comes down to the ground before East Prairie Road, where the overhead began
  (https://www.chicago-l.org/operations/lines/yellow.html). Few photographs of 1925-63 show the right of way: at Dodge
  in 1928 a wooden pole stands at the station's east end south of the tracks, with about five wires running east down
  the bank (https://www.chicago-l.org/stations/images/Skokie/dodge01.jpg; perhaps the line along Mulford Street rather
  than the railway's); at East Prairie Road on 26 March 1964, a year after the North Shore closed, wooden poles with
  crossarms stand beside the line (https://www.chicago-l.org/stations/images/Skokie/crawford05.jpg); the cut at Asbury,
  newly dug in February 1925, has none yet (https://www.chicago-l.org/stations/images/Skokie/asbury03.jpg). Later
  photographs show wooden poles with crossarms at the top of the cut (Florence Avenue, about 1975:
  https://www.chicago-l.org/trains/gallery/images/5000/cta75.jpg) and at the west end of the Channel viaduct (1978:
  https://www.chicago-l.org/trains/gallery/images/5000/cta53i.jpg). A pole line along the south side, as drawn, agrees
  with the one photograph of the North Shore's years that shows the line itself; whether it ran on the Channel viaduct's
  girder, as drawn, no photograph shows.
- **Checked:** the quick tests (`make check`) and the Evanston line driven both ways (`LINE=1 ./build/test segment 15
  24`), 0 failed; renders before and after of the steel structure at Fullerton, the Loop on Wabash, the Foster Avenue
  bridge, the embankment at Loyola, Granville and Morse, the Evanston line at Howard, south of South Boulevard and in
  Wilmette, and the North Shore's line from Ridge Avenue to East Prairie Road (unchanged there, pixel for pixel).

## The Shore Line north of Linden, first two miles (0.2.46)

The Evanston line runs on beyond Linden as the North Shore's own line, the Shore Line, through Wilmette to short of
Kenilworth: 2.7 km beyond the CTA's end of the line (`tools/build_line.py`, "north of Linden").

- **The way it went.** The North Shore left the 'L' at Linden Avenue and ran north to Greenleaf Avenue, west down the middle
  of Greenleaf, and north-west on its own right of way beside the C&NW to Kenilworth ("Trains ran interurban fashion in
  Greenleaf Avenue in Wilmette, a block north of Linden Avenue, to a private row on the east side of the C&NW"; "street-running
  on Greenleaf Avenue, double-track, just like any normal streetcar line": forum.trains.com, "North Shore Line, Linden,
  Wilmette"; CERA Bulletin 107, map 1, p. 174). Greenleaf's middle line is the map's Greenleaf Avenue (OpenStreetMap ways
  247983857, 252694367, 252694366, 59527846, 23129375, tagged as the old railway); the right of way's, the double track's
  middle 16 m east of the C&NW's east track (way 59237993): ESTIMATED from today's Green Bay Trail, which wanders across it.
  The curves' radii are ESTIMATED: 100 m off the 'L' into Greenleaf, 60 m from Greenleaf onto the right of way.
- **Linden, simplified.** In 1950 the North Shore's tracks passed some 40 m east of the model's Linden (today's, of 1993) and
  the CTA's terminal stood west of it, its station house at Linden Avenue and 4th Street (the ISGS air photograph of 1938-39).
  The model's line runs on from the model's platform, the CTA's runs end there (the driven CTA train stops at its bumpers'
  place, `line_cta_end`; the CTA's courses turn there), and the station house of 1913 stands at its own corner, on the
  outline of the building that still stands (way 182569314), its rear passage towards the 1950 terminal's platform, which is
  not modelled.
- **The street.** The double track lies in the paving, drawn with the street as in Milwaukee's streets (`build_street`):
  brick (ASSUMED), 15 m kerb to kerb (ASSUMED), the trolley wire hung from span wires on poles at the kerbs; the cross streets
  meet it as streets, with no gates, and the cars keep to their lanes beside the tracks. Each line's own streets come from its
  data (`line_streets`, src/line.h). The rails stand 0.24 m over the street's surface, as in Milwaukee.
- **Speeds.** "Wilmette—Eight (8) miles per hour across streets. Fifteen (15) miles per hour on Greenleaf Ave. Full stop
  southbound at Linden Ave." (the North Shore's rule book, in CERA Bulletin 107): 15 mph through Linden, round into Greenleaf
  and along it; 35 mph on the right of way (ASSUMED).
- **Stops.** Wilmette Ave. ("Wilmette Ave. (Main Station)"), placed between Wilmette and Central Avenues' crossings, and
  Forest Ave. ("Forest and Elmwood"), between Forest and Elmwood Avenues' (the rule book's list of stations; the folder of
  5 June 1949): low platforms and a shelter until each is modelled. The street stops at 6th, 8th and 10th Streets on
  Greenleaf were taken out before 1941-42 (CERA Bulletin 107, map 1). Lake Ave., a flag stop in the rule book, is not in the
  1949 folder and is left out.
- **Trains.** The Shore Line's runs now go on from Howard through Evanston to the end of the line built: 63 of them. The
  folder gives their times at Howard Street and North Chicago Junction only; the stops between are train 513's (p. 5: Howard
  6.13, Church St. 6.18, Foster 6.19, Noyes 6.20, Central 6.21, Linden 6.24, Wilmette Ave. 6.29, Forest Ave. 6.30), the same
  minutes after Howard for every train and before it southbound (ASSUMED); Church St. at the 'L''s Davis Street station.
- **Power.** The trolley wire ran from Howard to Isabella in 1950: third rail replaced it between Howard and South Boulevard
  only on 6 July 1963 (chicago-l.org, South Boulevard). The model had the later arrangement (third rail to South Boulevard);
  now: wire from Howard, third rail from Isabella to Linden (CL-IS), the North Shore's wire beyond Linden.
- **Wilmette Village Hall,** 1200 Wilmette Avenue, beside the right of way: a hall stood there from 1910 to 1975 (Henry J.
  Schlacks's, with Grecian columns: Wilmette Public Library's local history); the outline drawn is today's, of about 1975.
  A photograph of the hall in 1949 is in the library's collection, for a model later.
- **Ends** short of Kenilworth, where the line left its right of way to run round the C&NW's station grounds along Richmond
  Road ("Kenilworth—Fifteen (15) miles per hour on the streets"): the next stretch.

## The page's memory: the name boards' leak, and smaller vertices (0.2.47)

- The page's memory grew without end while a station's or a landmark's name was in view, until a phone's browser threw the
  page away and loaded it again (an iPhone after some minutes running: 600 MB and more, climbing fastest among the landmarks
  of the North Side). wasm-ld makes a module with no entry point a "command" and wraps each export in a call to
  `__wasm_call_ctors`, so every frame (`el_frame`) set sim.cpp's static objects back to their first state: the name boards'
  cache (`plCache`) was emptied each frame, every board in view was built afresh every frame, and none was ever let go. The
  constructors are now exported (`--export=__wasm_call_ctors`, which stops the wrapping) and run once by the page as soon as
  the program is made. Measured in a browser standing at Roosevelt Road: before, 438 graphics buffers made and none let go in
  45 s; after, none made in 8 minutes, the buffers and the program's memory flat.
- A vertex goes to the graphics card in 20 bytes, not 28 (`GpuVertex`, src/gfx.h): the normal's direction in three signed
  bytes and its length, which marks a lamplit surface (2) or stained glass (3), in a fourth. Meshes are built as before and
  packed as they are handed over (`MeshBuilder::finish`); the software renderer unpacks them. At the start, Roosevelt Road:
  540 MB of buffers (441 MB of it the 33 sections about the train, 58 MB the landmarks) becomes about 415 MB. The renders
  before and after differ by at most 2 in 255 in any pixel, by day and by night.
- The timetable is fetched again, up to three times, when the first fetch fails; if it never comes, the list's first entry
  says so (free runs only) instead of showing an empty list.

## The free camera, and the route at the top of the menu (0.2.48)

- A fourth choice beside the three trains, the Free camera (web/camera.svg): no train of the player's. It starts over the
  track 45 m short of any station of either route, 10 m up, looking along the line the way it runs north with the
  station's name board ahead, and goes where the keys take it: W A S D level, the way the view looks; Q and E down and up; Shift (the pad's ») four times as fast. Its pace
  grows with its height, from 6 m/s at the ground to 120 m/s high up. It stays above the ground and the lake, below
  2,500 m over them, and within 6 km of the line. R takes it back to its station, at the time it has reached.
  Right-drag (a finger on a phone) turns the view, as in a train. `sim_free_camera` (src/sim.cpp), `el_free_camera`.
- The world, the traffic and the drawing of things near the train (crossings, signals, the other trains' detail) go by
  the point of the line nearest the camera instead of the train's front. The player's own train is stood 60 km beyond
  the south end, out of sight and hearing and in no train's way, so that every timetable train runs; the CTA's trains
  take the camera's place for where they may appear unseen.
- No train's panels: the HUDs, the timetable card and the stop areas are not shown; the bar at the top gives the time,
  the date and the nearest station. The help and the phone's pad show the camera's own keys.
- The Route list at the top of the menu: the Skokie Valley Route (the main line, Chicago to Milwaukee) and the Shore Line
  Route (into Chicago over the Evanston 'L', to Linden Avenue and on into Wilmette), with each route's ends under it. It
  lists the routes the train chosen can run on: the free camera either; the Electroliner and the steel coaches the
  Skokie Valley; the CTA Evanston Express the Shore Line. Choosing the other route starts the simulator afresh on it.

## The Pittsfield and Carbide and Carbon Buildings (0.2.48)

Two towers of the Loop's north-east quarter, until now stacks of boxes, are modelled as they stood in June 1950 by
`src/loop_towers.cpp` (`loop_towers_model`; the kinds `pittsfield` and `carbide` in `tools/build_skyline.py`). Their
records in `data/skyline.json` now stand on OpenStreetMap's outlines and carry a `"model"` block; their tiers follow the
models (what their ground clears, where their name boards stand). Triangles close to and far off: the Pittsfield Building
26,163 and 1,678; the Carbide and Carbon Building 16,022 and 2,220. Far off (beyond the near skyline's 4.5 km) each is its
masses, its piers and window strips, a pane of glass to every three storeys of a strip (lit or dark after dusk as a block of
rooms), and its top; no pinnacles or ornament. The Carbide's crown and campanile are floodlit after dark, as the skyline's
other towers are by their records (the old record's top was too).

- **The Pittsfield Building** (Graham, Anderson, Probst & White, Alfred Shaw designing; foundations begun 1 November 1926,
  ready for tenants 1 October 1927, for the estate of Marshall Field), 55 E. Washington Street at the south-east corner of
  Wabash Avenue, its west face about 12 m from the 'L''s northbound track. Sources: the Commission on Chicago Landmarks'
  report (2001-02; on archive.org, CityOfChicagoLandmarkDesignationReports), with the firm's typical, tower and first floor
  plans of 1933 and photographs of 1927; the National Register's Loop Retail Historic District (1998, building 59); the
  Chicago Tribune of 28 May 1926, 20 November 1927 and 7 February 1959 as quoted by Chicagology; photographs of 2005 to 2024
  (Wikimedia Commons); OpenStreetMap's outline (way 124865459, 50.2 x 36.2 m).
  - "a 38-story steel-frame skyscraper with a rectangular 21-story base that covers the entire building lot -
    approximately 162 feet on Washington Street and 120 feet on Wabash Avenue ... with a central light court ... The
    17-story tower atop the base rises to 557 feet above the ground out as part of the sheer north face along the Washington
    Street facade. The east and west sides of the tower are set back at the 35th and 38th floors" (the landmark report).
    "The roof will be of copper, weathered green" (Tribune, 1926); "38 tenant floors plus a three story superstructure
    containing its elevator machinery", and on top the boiler's "steel furnace stack" (Tribune, 1959).
  - *The base*: the ground storey of polished black granite, its shop fronts in bronze with transoms of hard-edged Gothic
    tracery, the main entrance in the two middle bays of Washington Street and the second in the sixth bay of Wabash Avenue
    (the first floor plan), their vestibules lined in red Verona marble, bronze lanterns on the piers; the arcade over the
    sidewalk at the head of the ground storey, a pointed arch to every 1.25 m and a pendant lamp at each arch's foot (the
    report's photographs); four shop storeys over it with ribbed Gothic spandrels and tracery shafts on the piers rising to
    a band at the sixth floor; sixteen office storeys of gray terra cotta, the double-hung windows in pairs in recessed strips
    between projecting piers, ten bays on Washington Street and seven on Wabash Avenue (16-ft column centres, the report);
    the Gothic parapet with a pinnacle over each pier and taller ones at the corners; on the south wall, over the five storeys
    next door, PITTSFIELD BUILDING in the terra cotta (the report's photograph); the light court over the rotunda.
  - *The tower*: four bays of the Washington Street front (21.3 m) by 16.8 m, its east and west faces standing out 2.1 m over
    their middle 10.7 m up to the 35th floor (the tower floor plan: 74 by 55 ft, the projections 7 by 35 ft); parapets with
    pinnacles at the setbacks; the 38th floor and the gabled attic set in on all sides, three gables to north and south and
    one to east and west, each over a column of windows with a lancet in the gable, pinnacles at the corners; the pyramid of
    copper weathered green, its hips crocketed, two dormers on its long faces and one on its short, pinnacles about its top
    and the lantern round the boiler stack, open at the top, its four pinnacles 169.8 m (557 ft) over the sidewalk.
  - *After dark* the offices light one by one (about a fifth of them), the shops, the lobbies and the arcade's lamps at dusk.
    No floodlighting was found ("Not documented", the old record).
  - ESTIMATED: every height but the top's (the ground storey 5.5 m, the shop storeys 3.9 m, the office storeys 3.7 m: the
    base's roof 80.3 m, the 35th floor 128.4 m, the 38th 139.5 m, the eaves 146.9 m, the pyramid's top 161.6 m); the tower's
    width as four of the base's bays (21.3 m; the plan scales to about 74 ft); the top stage's plan (17.7 by 12.5 m) and the
    pyramid's and the lantern's proportions, from photographs; the windows' sizes; the light court's size (the typical floor
    plan, 21.2 by 12.8 m). ASSUMED: the shop fronts' detail and their signs left blank (their names in 1950 unknown); the
    alley side (Garland Court) plain above a bay of granite at the corner, a freight door near its south end; the party
    wall's height (the neighbour's five storeys); the dark panels between the top stage's gables (blind panels or louvres in
    the photographs); the copper's shade in 1950.
- **The Carbide and Carbon Building** (Burnham Brothers, 1929; built by Paschen Brothers), 230 N. Michigan Avenue at the
  south-west corner of South Water Street (today East Wacker Place), about 150 m from the 'L' at Lake and Wabash. Sources:
  the Commission's report (1989, reprinted 1996; archive.org); the Chicago Tribune of 30 January 1927 and 13 May 1928, the
  architects' elevations of the tower and the entrance (1928) and photographs of 1929 and 1934 (Chicagology); a photograph of
  the 1930s (Chicago Architectural Photographing Co., P-5023), photographs of about 1950 (the Archie family's slides), 1951,
  1989 and 2004-2020 (Wikimedia Commons, the report); OpenStreetMap's outline (way 147400407, the 1929 building's part of
  the Pendry hotel's outline, 39.5 x 25.5 m).
  - "The first three stories will be of highly polished black granite; the balance of the building will be faced with dark
    green terra cotta, with various lighter shades worked into the design. Gold faced terra cotta will be interpolated with
    the green to emphasize certain decorative features. These will be flood-lighted." (Tribune, 13 May 1928). "dark green
    mottled terra cotta interspersed with lighter shades of green on floors four through twenty-six. This scheme is carried
    through to the top of the fifty-foot mast or campanile. Gold terra cotta trims the pilasters and piers and noticeably
    accents the campanile. A band of gold terra-cotta flower medallions marks the break between the black granite base and
    the varigated green terra-cotta" (the landmark report). The site "will front eighty-four feet on the boulevard ... a
    north frontage on East South Water street of 131 1/2 feet" (Tribune, 1927).
  - *The base*: three storeys of black granite, the shops' windows and the 2nd and 3rd floors' windows over bronze
    spandrels; on Michigan Avenue the entrance two storeys high in the middle two bays, its bronze grille over the doors,
    CARBIDE AND CARBON BUILDING on the doors' head, the frieze of black and gold tiles over it, a bronze lantern either side
    (the elevation of 1928); CARBIDE AND CARBON BUILDING in gold letters along the granite's head on both fronts; the band of
    gold medallions; twenty storeys of green terra cotta, thirteen bays on South Water Street and eight on Michigan Avenue,
    a window to each between the piers, some piers of the lighter greens, gold strips on the piers and gold bosses in the
    spandrels of the 4th to 6th floors; the parapet's gold coping and crests.
  - *The tower*: at the north-east corner, flush with both fronts, five bays square (15.9 m), fourteen storeys more; the
    crown: its corners stepped back at the 38th floor with gold on the steps' edges, the middle of each face carried up a
    storey with three windows under a gold band; over that, set in, the last storey, a band of gold, the frieze of
    gold-rimmed medallions and the parapet; the four corner piers rising free with gold fins and caps; the campanile, a
    stepped plinth and a chamfered shaft of gold terra cotta with a stack of green panels up each face and near the top a
    round boss of green in a gold ring, its crest of gold at 153.3 m (503 ft).
  - *The mast*: a slender mast on the campanile, about as tall again, in the Archie family's photograph of about 1950
    (Commons, 1950+A003030) and the photograph of 1951 ("Foot of Magnificent Mile in 1951"), not in those of 1929, 1934 and
    1989. Chicagology notes that "The tower has a beacon which no longer is used". Drawn to 168 m.
  - *After dark*: the offices' windows (about a quarter of them), the shops, the lobby behind the grille, the lanterns; and the
    crown's top storey, the corner piers and the campanile floodlit once it is properly dark, each in its own colour (the gold
    bright), by the rule the skyline's other towers follow in `tools/build_skyline.py`: floodlit if the research says it was
    floodlit or carried a beacon at some point, 1950 not verified. Floodlit when built: "The building is left dark until the
    twenty-fourth story is reached, which is the start of the tower. The flood lighting starts here and gradually tapers off
    until, at the thirty-fifth floor, the tower is dark. The brilliantly lighted tower corners rise from this darkness, as
    does also the foot of the campanile which tops the building." (The American Architect, December 1929); "Visible by day
    from most parts of mid-town Chicago and flood lighted at night" (the company's brochure of 1932, quoted by the report);
    the Tribune's night photograph of 11 February 1934 shows the crown and the campanile lit. Nothing found shows whether it
    was lit in 1950; the gold top has been lit every night since 16 November 2007 (Wikipedia; the Chicago Architecture
    Center). Drawn: the top only; the shaft's wash from the 24th floor (fading out by the 35th) and the gold low on the
    building are left dark. `FLOODLIT` in `src/loop_towers.cpp` turns it off.
  - ESTIMATED: the tower's size (five bays, 15.9 m square; about the quarter of the lot the zoning of 1923 allowed above
    264 ft) and the storeys' heights (the ground storey 5.4 m, the granite to 12.6 m, storeys of 3.4 m: the base's roof
    80.6 m, the shaft 128.2 m, the crown 136.4 m), the crown's steps and the corner piers' size, the campanile's width
    (4.3 m), the window counts (from photographs), the mast's height (about the campanile's again, from the photographs of
    1950 and 1951). ASSUMED: the red lamp on the mast's top (no photograph or text shows a lamp; its purpose, a flagstaff or
    an antenna, was not found); the floodlighting in use in 1950 (the skyline's rule, above); the entrance centred on the
    Michigan Avenue front; the shop fronts' detail; the south wall plain to the neighbour's five storeys (222 N. Michigan,
    today part of the hotel) and windowed above; the granite carried round to Garland Court; the green's and the gold's
    shades under the soot of 1950.
- **Positions.** The Pittsfield's record stood about 6 m east and 2 m south of the building's outline, the Carbide's 16 m
  east and 4 m south of its own; both now stand on OpenStreetMap's outlines (41.8829527, -87.6257356 and 41.8866087,
  -87.6250094), the street grid turned 0.52 and 0.68 degrees. Neither is moved off the tracks by `tools/build_skyline.py`.
- **The scene.** No building of today's scene stands on the two landmarks' new grounds, so none needs taking out. One comes
  back when the main line's scene is built again: 17-25 N. Wabash Avenue (way 147476145, the Wabash Jewelers Mall, five
  storeys, the Pittsfield's southern neighbour), left out until now because the old record's ground overlapped it.

## The Granada and Uptown Theatres (0.2.48)

Two movie palaces near the line, until now stacks of boxes, are modelled as they stood in June 1950 by `src/theatres.cpp`
(`MODEL_GRANADA`, `MODEL_UPTOWN_THEATRE`), each drawn whole within the near skyline's 4.5 km and as its masses beyond
(triangles close and far: the Granada 11,742 and 204, the Uptown 7,950 and 159). Both records now stand at their plans'
centres, with `"model"` blocks (the street grid 1.6 and 0.8 degrees off the frame's axes).

- **The Granada Theatre** (1926; Levy & Klein, Edward E. Eichenbaum designing, for the Marks Brothers; Balaban & Katz's from
  1934; demolished 1989-90), 6427-41 N. Sheridan Road, on the east side a little north of Devon Avenue, the North Side 'L'
  close behind its stage. Sources: Wikipedia ("a 3,400-seat movie palace located at 6427-41 North Sheridan Road"; Granada
  Center, 1991, on the lot); Cinema Treasures, theatre 362 (3,448 seats, 1,833 on the floor and 1,615 in the balcony; "the
  proscenium was 60 feet wide and the stage 32 feet deep"; a commenter's "cream-colored terra cotta facade"; photographs of
  1929, about 1943 (captioned 1938, but its marquee shows films of 1943), about 1947, the 1940s, about 1950, 1953 from the
  'L', 1956, January 1957 in colour, 1960, the back from the 'L', and the Historic American Buildings Survey's of the late
  1980s); Legends of America ("The three-story structure was 92 feet tall", "a 93-foot-wide rectangular marquee facing West
  on Sheridan Road", "In 1940, the marquee was reduced to a smaller trapezoidal marquee", "The original vertical 'Granada'
  sign, which rose nearly 130 feet, was also removed", "The stage was 32 feet deep and 98 feet wide"); the 1938-39 air
  photograph (ISGS) for the plan; aerial photographs of 1966 (CTA) and the 1970s (Loyola University Archives) for the roof.
  - *The plan:* the theatre on the air photograph between the building line on Sheridan Road and the lot's east line by the
    'L', its south and east walls where Granada Center's stand (OpenStreetMap ways 210395470, 1287446032): 50.4 m east and
    west, 49.2 m north and south. Along Sheridan Road the frontispiece at the south corner, over the open corner lot toward
    Devon (a filling station in the 1940s), and north of it the three-storey wing of shops and offices; behind them the
    lobby block, the auditorium and at the east end the stage under its fly loft.
  - *The frontispiece:* cream terra cotta in the Spanish Baroque, its finial at 28 m (the 92 ft): the great arched window over
    the marquee with a stained-glass rose at its springing, in a broad archivolt of bosses and panels between twisted columns
    on pedestals under pinnacles; an arched window either side between twisted columns, a terra-cotta balconette under it and
    a shell over it; panels of ornament up the outer piers; a frieze, dentils and the cornice along the shoulders with six
    pinnacles; over the middle the crest, a baroque gable pierced by three round-headed arches, the middle one larger, with
    pinnacles and shells on its shoulders and the finial on top. The doors and the box office under the marquee, poster
    cases either side.
  - *The marquee of 1940* (the photographs of 1956 and 1960): a trapezoid, GRANADA in lights on a dark panel between two
    attraction boards on its face, boards on its slanting ends, the Balaban & Katz plaque on top, bulbs round every face and
    under its soffit.
  - *The vertical sign* of the photographs of the 1940s and 1950s (the first, of 1926, with MARKS BROS over it and a crown, was
    gone by about 1943): GRANADA a letter to a box, white letters on maroon (the colour photograph of January 1957), each box
    edged in neon, one over another on a steel spine at the frontispiece's north corner, a little frame on top, braced back
    over the frontispiece to the lobby block's roof.
  - *The north wing:* six bays of paired windows between pilasters over shops with awnings, a cornice and a parapet with urns,
    in cream terra cotta; the driveway to the back under its north bay ("North driveway entrance under the Granada building",
    Cinema Treasures).
  - *The auditorium and the stage:* red-brown brick between cream pilaster strips over a cream base, a cream band at the top
    with a large lozenge in each bay (the photographs of 1929, about 1950, January 1957 and 1960), a coping; urns along the
    north wall's coping (1929); exits and fire escapes; lamps on the south wall's strips (1960). The lobby block's south face
    over the corner lot in cream brick with a band of smaller lozenges. A hipped roof over the auditorium, its ridge running
    east and west; the fly loft over the stage; the water tank on its trestle, GRANADA THEATRE on it (about 1950, 1953, 1957).
  - *After dark* the marquee's bulbs, boards and name, the sign's letters and its boxes' neon edges, the lamps along the south
    wall and the shops light at dusk; the grand lobby glows through the great window and the rose shows its colours; the
    offices light one by one.
  - ESTIMATED: the plan and its parts (the frontispiece 26.8 m wide, the north wing 22.4 m, the lobby block 11 m deep, the
    auditorium 29.1 m, the stage 10.3 m); every height but the 92 ft (the auditorium's walls 24.5 m, the lobby block 22 m, the
    north wing 13.3 m, the fly loft 29.4 m, the roof's ridge 34 m: about as high over the wall from Devon Avenue as the band at
    its top, in the photographs of about 1950 and 1957); the windows' sizes; the marquee (its face 17.6 m long, 4.4 m out,
    4.3 to 7.3 m); the sign (boxes 2.4 by 0.9 by 3.15 m, 8.7 to 32.9 m, its frame to 34.7 m); the water tank (2.3 m radius, its
    top at 36.3 m) and its place over the stage's south end. ASSUMED: the marquee's texts (AIR COOLED, TWO FEATURES, BALABAN
    AND KATZ, STAGE AND SCREEN); the neon's colour on the sign's boxes (red); the rose's colours; the north and east walls'
    openings and fire escapes; the shops' signs and awnings; the lamps on the south wall in 1950 (seen in 1960).
- **The Uptown Theatre** (1925, Rapp & Rapp for Balaban & Katz), 4814-16 N. Broadway, Lawrence Avenue and Magnolia Avenue,
  170 m west of the track at Lawrence. Sources: the National Register nomination of 1986 (archive.org): "The main, Broadway,
  facade rises one hundred and four feet to an arched and pinnacled top"; the marquee then there "spans the facade's entire
  sixty foot width and angles in at the sides to form a large trapezoid" (of the 1950s); "The grande window set above the
  marquee is guarded by an arcade of four columns having decorated shafts rising to a pierced entablature three-fifths of the
  way up the arch"; the Grande Lobby block "travels west one hundred and seven feet where it intersects the Lawrence Avenue
  Exit Lobby wing", which "extends one hundred and eighty-three feet south"; on Lawrence "The east thirty feet of this face
  rises sixty-seven feet", with the radio studio's "two floors of paned windows set in a decorative terra cotta arch" and a
  second marquee, and "The west one hundred forty and one-half feet of this face (the stage back-wall) rises ninety-seven
  feet to the parapet wall. The first eleven feet are of a smooth rustication done in terra cotta ... crowned by a row of
  light bulbs set in a single terra cotta band"; Magnolia's front "carries the rustication, brick diaper pattern, and terra
  cotta banding and cornice around"; "The entire building is clad in buff brick and terra cotta, except for the north faces
  which are of common brick". Historic Theatres, "Vertical theatre signs" (1997): "simple cut-out letters are all that ever
  graced the main facade" (no blade sign); three marquees and two roof signs; neon for the bulbs in the "early '50s". Cinema
  Treasures, theatre 69: photographs of 1925, 1942 from the north and from the south, October 1951 (under the marquee), 1957,
  February 1957 and March 1958 (from the 'L'). OpenStreetMap ways 210382282 and 210382283 for the plan.
  - *The Broadway front:* cream terra cotta, two towers a little proud of the middle with a window over another and a diamond
    lattice on their faces, each ending in an open lantern under a pyramid and a finial; between them the great window in a
    broad archivolt, its arcade of four twisted columns to the pierced entablature, bars radiating in its head; over the
    middle the crest curving up to an open arch (the belfry), lattice, pinnacles and a finial. The doors either side of the
    box office.
  - *The marquee of 1925,* still there in 1951 (the photograph of October 1951 shows its ornate soffit and bulbs): boards on its
    face and slanting ends, bulbs all round and under it, and over its middle the crest with UPTOWN in lights under a round
    medallion.
  - *The vertical UPTOWN:* cut-out letters lit by bulbs, one under another on a steel frame at the front's north corner, reading
    from the north and from the south (1925, 1942, 1957), braced back over the tower to the roof.
  - *The roof sign,* UPTOWN THEATRE in letters lit by bulbs on a steel frame on the Grande Lobby's roof, facing south (1925,
    1942); from behind, its frame and the letters' sheet-metal backs (as the photograph of 1942 from the north shows them), unlit.
    The vertical letters likewise have their backs between their two lit faces.
  - *The rest:* the Grande Lobby block, its south side over the shops on Broadway a lattice of cream terra cotta (1925); the
    stage's back wall and the exit lobby's front on Lawrence, the auditorium's and the stage's walls on Magnolia (the
    rustication and its row of bulbs on Lawrence, buff brick in a diaper, the bands and the cornice; the dressing rooms'
    windows, the exits, fire escapes and the cast-iron canopy over the Grand Foyer's exits on Magnolia); the north faces in
    common brick with two stair towers; flat roofs with vents, the stage's smoke vents and the Grande Lobby's skylight.
  - *After dark* the marquee's bulbs and boards, its crest, the vertical letters, the roof sign and the row of bulbs on Lawrence
    light at dusk, the Grande Lobby glows through the great window, the offices one by one.
  - ESTIMATED: the auditorium's walls (27.5 m), the Grande Lobby block (23.5 m), the towers (27.4 m) and the crest (to 31.7 m,
    the 104 ft), the stage's depth (15.6 m), the stair towers (10 m); the marquee (its face 11.6 m long, 5 m out, 4.3 to 7.2 m,
    its crest to 9.4 m); the vertical letters (2.85 m high, their frame 10.4 to 33.2 m and 3 m out); the roof sign (26 m long,
    its letters 3.7 and 2.9 m high, its frame to 32.6 m). ASSUMED: the roof sign's letters still up in June 1950 (seen in
    1942; its frame stood empty by 1958); the marquee's texts (BALABAN AND KATZ UPTOWN, TWO BIG FEATURES, AN ACRE OF SEATS on
    its ends); the Lawrence marquee's form and text; the openings in the north faces and on Magnolia; the roofs' vents and
    skylight.
- **The records and the scene.** The Granada's record moves to its plan's centre (41.999222, -87.660153; it was 41.99947,
  -87.66017, at the lot's north end) and the Uptown's to its (41.969401, -87.660403; it was 41.9696, -87.6606), their ground
  tiers now their plans' parts; their name boards move with them (the Granada's to the water tank's top, 36.3 m; the
  Uptown's to its vertical letters' frame, 33.2 m). The Granada's stage tier leaves out its north-east corner under the 'L', so
  that the record is not moved off the tracks. The scene is to be built again for what the new tiers clear and give back:
  Granada Center (OpenStreetMap ways 210395470 and 1287446032) stays cleared; at the Uptown the shops at 4812 N. Broadway
  (210382274, built 1913), the four-storey building at 4818-22 N. Broadway (210382284, built 1907; Benson & Rixon's in 1942,
  Weissman's in 1957) and the house at 4823 N. Magnolia (210382288, built 1898) come back (the assessor's years): the old
  tiers' boxes, which did not follow the theatre's plan, had cleared them. The Uptown's main ground tier stops 0.3 m short of
  its east wall and the Grande Lobby's 0.6 m short of its north wall, where those buildings share its walls.

## The Merchandise Mart and the Auditorium Building (0.2.48)

Two landmarks of the Loop's ends modelled as they stood in June 1950 by `src/mart.cpp` (`mart_auditorium_model`, for the
model kinds `mart` and `auditorium`): their records (`data/prominent.json`, `data/grantpark.json`) now say `"model"`, and
their tiers follow the models (what a scene build clears round them, and where the name board stands). Triangles close
to and far off: the Merchandise Mart 45,800 and 870, the Auditorium Building 22,800 and 970.

- **The Merchandise Mart** (Graham, Anderson, Probst & White, Alfred P. Shaw; opened 5 May 1930), Wells Street to
  Orleans Street, the river to Kinzie Street. Sources: Wikipedia (Merchandise Mart; Merchandise Mart station); chicago-l.org
  (Merchandise Mart station); the Curt Teich postcards of 1941 by day and by night (Newberry Library, on archive.org as
  nby_1BH2117 and nby_1BH2118); the Cook County air photograph of 1938-39 (ISGS); OpenStreetMap's outline (way 28293211).
  - Wikipedia: "A warehouse block stands as the 18-story bulk of the building. Ribbon piers define the windows, and the
    building's chamfered corners, minimal setbacks, and corner pavilions disguise the edges of the mass"; "The south
    corner pavilions are of greater height than the north corner pavilions"; "bronzed framed display windows ... on the
    south, west and east boundaries"; "The 25-story central tower ascends with a peak in the form of a skyscraper, and
    rests in the southern half of the building"; "Deeply recessed portals occur between raised panels, and are adorned
    with medallions featuring the interlocked initials of the Merchandise Mart"; "Fifty-six American Indian chiefs
    circled the tower's crown ... Three and a half feet wide by seven feet tall" (removed in 1961); roof 340 ft.
  - Modelled: the plan on the street grid (1.15 degrees north of east): the river front with the entrance bay 1.35 m out
    under the tower, Wells Street's front along the 'L', Kinzie Street's, the Orleans front's diagonal bent where its
    outline bends; chamfered corners. The fronts in ribbon piers every 3 m or so with a window between them on every
    storey (sash bars along Wells Street, the river and the tower, where the trains and the walks pass close), the
    windows and spandrels set back behind the piers; the base of bronze-framed display windows and the second storey's
    windows under a belt, on a granite plinth; twelve storeys of the shaft; the upper band (a storey, a belt, two
    storeys of tall openings with bronze panels between them, a belt, the attic storey) under a cornice and a parapet
    with small square openings, 79 m. Corner pavilions on the plan's corners (south-east, north-east, north-west,
    south-west) and one on the Orleans front's bend, plain stone with windows in pairs, two storeys over the roof under
    hipped green roofs, the southern ones higher. The tower: its front from the base's belt to its crown in the same
    piers, the main entrance at its foot (a portal two storeys high, a glass screen in bronze over bronze doors, raised
    panels with the Mart's medallions either side); four more storeys over the roof; the crown set back with chamfered
    corners, a storey of windows, the frieze of the 56 chiefs' heads (fourteen to a face, each a face under a war
    bonnet in terra cotta), its parapet at 340 ft (103.6 m) and an eight-sided hipped roof to 112 m. On the main roof a
    long penthouse and two elevator penthouses.
  - After dark: windows lit one by one (about a fifth of them), the display windows and the lobby's screen from dusk;
    and **floodlit by the skyline's rule** (a tower the research says was floodlit at some time is lit; June 1950 not
    verified): the record's note from Wikipedia, "the central and corner towers, along with the columns between each
    window on the setbacks, bathed nightly in an upwardly focused white light", and the postcard of 1941 by night shows
    the upper band, the pavilions and the tower so. The upper band's piers, stone, belts and parapet, the pavilions over
    the roof and the tower from the setback up come on as the skyline's floodlit tops do, once it is properly dark.
  - The 'L': the Mart's east wall stands 12.7 to 13.1 m left of our track, 8.8 m beyond the southbound one; nothing of
    the model stands out of it by more than 0.5 m (the cornice at 77 m; the belts 0.3 m), so it is 3.7 m or more clear
    of the stand-in 'L' station's west platform, which runs along it only from s = 10,655 to Kinzie Street (s = 10,665),
    and clear of its house and stairs (north of Kinzie Street). The rails are 7.5 m over Wells Street there: the
    second floor's level, where the station's fare control was.
  - ESTIMATED: every height from the postcards' proportions, scaled by the tower's cited 340 ft (the ground floor 6.6 m,
    the second floor's top 11 m, storeys of 4.0 m, the parapet 79 m; the pavilions 87.4 and 85.2 m to their eaves, 92.6
    and 89.6 m to their apexes); the piers' spacing (about 3 m: 4,000 windows on some 600 m of fronts and 18 storeys)
    and depth; the tower's width (the entrance bay's on the outline, 22.1 m) and depth (22 m), its crown's setback, the
    chiefs' frieze's height on it; the portal's size. ASSUMED: the pavilion on the Orleans front's bend (two hipped roofs
    show near the south-west corner on both postcards); the roofs' green copper (the postcards' colour); the penthouses
    (the long one from a long shadow over the middle of the roof on the 1938-39 air photograph); the lit share of the
    windows; that the floodlighting was in use in June 1950.
  - Not there in June 1950, so not drawn: the Merchants Hall of Fame's busts (1953), the canopy over the south entrance
    (1962), the CTA's offices (1952).
- **The Auditorium Building** (Adler & Sullivan, 1887-89; Roosevelt College's since 1946-47), Congress Street from
  Michigan Avenue to Wabash Avenue; the 'L' runs 12.7 to 13.3 m west of its Wabash front. Sources: the National Register
  nominations (1969 and 1975); Industrial Chicago, vol. 1 (1891), pp. 194-196; the Historic American Buildings Survey,
  IL-1007 (sheet 3 of 7, the east elevation by photogrammetry, June 1965, with its heights; sheets 2, 4 and 5, plans and
  sections of 1963; the photographs of July 1963, the exterior from the south-east among them; on Wikimedia Commons);
  Wikipedia (Auditorium Building (Chicago)); a photograph of the Wabash front of 1892 (Commons); OpenStreetMap's outline
  (way 124873917).
  - "362' on Congress, 187 1/2' on Michigan and 162' on Wabash"; "On the first three stories, the walls are of resticated
    grey granite. The upper seven are of dressed Indiana Buff (Bedford) limestone" (NR 1969); "With the widening of
    Congress Street, the entire south bay of the ground story of the building was opened into an arcade to accommodate the
    sidewalk. This cut out shops, a bar and some of the theater lobby" (NR 1969: in 1952); "The main structure is 145 feet
    above the sidewalk; the tower ... 240"; "The tower is in the center of the Congress street front ... 70x41"; "the
    union of the fourth, fifth, sixth and seventh in one architectural story by means of piers, pilasters and arches, and
    the extension of this system to the eighth and ninth stories"; "The grand balcony on the east front; the tower, with
    its attic colonnade, more Egyptian than Doric"; "the peculiar entresol over the Congress street entrance"
    (Industrial Chicago). Wikipedia: bays 16 ft wide; "a 1-2-4-2-1 pattern"; "three arches lead to the theater"; the
    hotel's entrance "a set of three arches on Michigan Avenue. Above the Michigan entrance is a six-bay-wide loggia with
    square piers at either end, monolithic columns between each bay, and monolithic lintels above"; "each bay has arches
    spanning the fourth to seventh stories, each with two windows per floor"; "two double-height arches on the eighth and
    ninth stories, along with a tripartite window on the tenth floor"; "The tower has additional arches, topped by a
    loggia and a small, windowless penthouse".
  - Modelled: the plan on the grid (1.6 degrees north of east): Wabash Avenue's front in ten bays, Congress Street's in
    nine either side of the tower, Michigan Avenue's in ten with the corner pier at its south end, its north end set
    back (as the outline has it); the base (the ground storey and the second in rock-faced dark granite with their
    coursing, the third in lighter granite, a cornice at 52.37 ft), the arcade over each bay from the fourth storey to
    the seventh (two windows to a storey, dark spandrels, the seventh's half round with its mullions, an archivolt, the
    pilasters), two arches to a bay on the eighth and ninth, the tenth's windows of three lights between colonnettes,
    the cornice (141.15 to 143.95 ft, HABS). The ground storey: shop fronts on Wabash Avenue (the offices' doorway in its
    fifth bay) and on Congress Street, closed on the street line as before 1952; on Michigan Avenue the porch, 1.7 m out
    over the middle six bays: the hotel's (in 1950 the college's) three arched doorways, the loggia over them glazed
    between its monolithic columns, the balcony on its roof with a balustrade. The tower: on Congress Street the three
    arches into the theatre, two storeys high, dark (the theatre closed in 1941), and the entresol over them; its storeys
    to the cornice in the arcade's order; over the roof its arches (three on the long faces, one on the short), a belt,
    the attic colonnade before a dark gallery, a band of small windows, a cornice on corbels at 222.76 ft and its top at
    238.29 ft (HABS), and the small windowless penthouse. The roofs: the ranges round the theatre at the main roof, the
    theatre's lower roof with the stage house, the banquet hall over the theatre and its skylight, and the six hipped
    skylights over the hotel's dining room along Congress Street (HABS 1963). The north walls in common brick.
  - After dark: about half the windows lit (Roosevelt College's evening classes), the shops on Wabash and Congress and the
    college's doorways from dusk; the theatre's arches dark. Not floodlit.
  - The lantern of 1889 on the tower (Wikipedia: "When built, the tower was topped by a 30-foot lantern"; Industrial
    Chicago: "a two-storied structure, or lantern, of iron and terra cotta, twenty-five feet high") is not drawn: HABS's
    elevation of 1965 shows it "reconstructed from photographs", so it was gone by then; when it went was not found, and
    it may still have stood in 1950. UNSETTLED.
  - ESTIMATED: the arcade's head (30.5 m); the storeys' sills and heads within the system; the arches' and windows'
    sizes; the tower's base storeys (four bays of the arcade's order) and its arches' heights over the roof (from the
    1965 elevation); the theatre's roofs, the stage house's, the banquet hall's and the skylight's sizes (from HABS's
    longitudinal section); the ranges' depths behind the fronts. ASSUMED: the loggia glazed by 1950 (it was enclosed at
    some time); the shop fronts' form in 1950; the penthouse's size; the limestone darkened by soot; the north walls'
    windows; the lit share of the windows.
- **For the next scene build** (`tools/build_scene.py`): no building of today's scene stands in either plan (the old
  tiers had cleared them). The new tiers still clear the Mart's own outline (way 28293211), the Auditorium's (way
  124873917) and Roosevelt University's Wabash Building of 2012 (way 143274999, which runs into the Auditorium's main
  tier); the Auditorium's north tier now stops short of its north wall, so the Fine Arts Building (way 124873922, 1885),
  which the old tier had cleared, comes back.
- The Mart's name board stands at 112 m (it stood at 103.6 m). The record of the Mart's ground: 185.0 m at its centre,
  182.4 to 185.0 m under it (lower towards Kinzie Street: the plinth shows there).
- The stand-in 'L' station at the Merchandise Mart (s = 10,705, platforms 10,655 to 10,755) stands mostly north of
  Kinzie Street. The station of 1930 had its platforms between the river and Kinzie Street along the Mart's east wall
  (chicago-l.org: "The platforms occupied the site of the former Kinzie Street station"; "Auxiliary exits were located at
  the north end of both platforms to the corner of Kinzie and Wells streets"), its fare controls on the Mart's second
  floor, a transfer bridge at the south end to North Water terminal's platform (closed 1 August 1949, still standing in
  1950). Not changed here (src/sim.cpp places it).

## The Edgewater Beach Hotel and Nash Motors' Kenosha plant (0.2.48)

Both are modelled as they stood in June 1950 by `src/edgewater_nash.cpp`. **Nash Motors' main plant, Kenosha** (`nash`,
model kind `nash`; its record in `data/prominent_wis.json` has its `"model"`, its `"grounds"` and tiers for the blocks of
1950): triangles close to 35,900, far off 1,310. **The Edgewater Beach Hotel** (`edgewater`, model kind `edgewater`; its
record in `data/demolished.json` has its `"model"`, tiers for its buildings and gardens and `"grounds"` for its lawns and
its lawns): triangles close to 38,900, far off 1,600. Its beach and the lake in front of it are the world's own ground of
1950 (the last section below).

- **Nash Motors' main plant** (the Thomas B. Jeffery Company's from 1902; Nash Motors' from 1916; Nash-Kelvinator from
  1937), 52nd to 60th Street, the North Shore's double track running through it for half a mile. Sources:
  - The vertical air photographs of 21 August 1956 (Kenosha County, frame 2R-18, 1:20,000) and 12 August 1937 (frame
    25-2328), UW-Madison Robinson Map Library via the State Cartographer's WHAIFinder: georeferenced by hand on 52nd and
    60th Streets, 30th Avenue and the tracks (about 0.26 m and 0.85 m a pixel; the relief of a building displaces its roof
    by up to half its height); the USGS 1:24,000 Kenosha sheet of 1958 (polyconic, NAD27), whose railway symbol lies about
    10 m east of the route's track (itself read off that sheet, 10-15 m uncertain).
  - The Kenosha History Center's photographs (UW-Madison Libraries Digital Collections, "Kenosha's Lost Industries"):
    the views of 23 and 26 May 1952 of Building 44 (west of the tracks, "part of a $5 million body plant expansion
    announced in 1950") and Building 45 (Service and Export, north of 52nd Street) going up, naming the existing Building
    20 (Assembly), Building 30-35 (Auto Store and Loading) and Building 40 (Painting) "at intersection of 52nd Street and
    Chicago North Shore and Milwaukee Electric Railroad tracks"; obliques of about 1952-55 looking west and north-west
    (the power house's six stacks by the tracks, the water tower "painted with the Nash logo"); the view down the double
    track under a covered bridge lettered Nash in script (ca. 1930-54); the North Shore Line's own illustration of the
    plant, 1920s (two tanks lettered NASH on the five-storey block). allpar.com (a search extract; the page is paid): the
    engine test cells of 1942 at 30th Avenue and 52nd Street, "the site of the old Nash baseball diamond"; a government
    plant of 230,800 sq ft leased in the war and bought by Nash in 1946.
  - The frame: east and south from the record's point (7 m west of our track, half way between 52nd and 60th Streets);
    our track runs at u = 7.09 - 0.00154 v.
  - **East of the tracks**: the daylight block of five storeys at 52nd Street (the north end of Building 20; concrete
    piers, steel sash of many lights, two wooden tanks on its roof); the sawtooth assembly building south of it to about
    56th Street, its wall along the tracks brick with a window of steel sash to each 25 ft bay and a loading door every
    fifth, the teeth's gables along its top, a range of two storeys along 26th Avenue; the south-east block widening to the
    C&NW's Kenosha-Rockford line and stepped along it; the power house by the tracks at the south end, its tall arched
    windows and six stacks; the office at 25th Avenue and 57th Street and the old Jeffery shops beyond.
  - **West of the tracks**: the test cells of 1942 (a block of two storeys, twelve cells and their stacks); the shed on
    52nd Street and the covered bridge from it over the tracks to the five-storey block, lettered Nash on both faces; the
    hall of Building 30-35, its roof lettered KENOSHA with an arrow to the north (an air marker on the photograph of 1937);
    the wartime plant on 30th Avenue (sawtooth roofs); four ranges with monitor roofs along 60th Street, their gable ends
    to the tracks, a stack; the water tower with Nash on its tank, two tanks and a shed by the yard; the open yard where
    Building 44 went up in 1952. Three Nash sidings beside the North Shore's tracks, seven box cars on them.
  - *After dark* about half the shops' windows and the sawtooth glazing lit (two shifts), the power house's windows, a
    red lamp on the water tower and on two stacks.
  - Not in June 1950: Buildings 44 and 45 (1952; Building 45's outline on today's map, way 676364540, is cleared by the
    record's `"grounds"` when the scene is built again) and the second bridge, to Building 44.
  - ESTIMATED: every height (the sawtooth eaves 7.5 m and ridges 11 m, teeth of 25 ft; the daylight block 22 m; the shed
    17 m; the power house 17 m and its stacks 46 m; the water tank's bottom 33 m and top 43.6 m; the monitor ranges 9-10 m
    to the eaves); the blocks' places to about 5-10 m; the walls along the tracks 26 m from our track either side, the
    sidings between; the bridge's height (its floor 11.6 m, over the line's feeders, which the poles carry 10.5 m over the
    rail). ASSUMED: the shed on 52nd Street standing by 1950 (it is not among the buildings of 1952); the bridge there in
    1950 (its photograph is dated only ca. 1930-54); the KENOSHA marker still on the hall's roof; the two tanks on the
    daylight block (seen in the 1920s illustration); the red lamps; the colours (red-brown brick, the daylight block and
    the test cells cream; "cream and red brick" in a guidebook).
  - For the scene's next build: way 676364540 goes (the yard north of 52nd Street); nothing else of today's map stands on
    the plant's ground (the site is cleared). East of 26th Avenue today's map has open ground where houses stood in 1950
    (the 1956 photograph shows them); the scene has nothing there to stand in for them.
- **The Edgewater Beach Hotel** (Marshall & Fox; the main building opened 3 June 1916, the tower building, "Unit No. 2",
  9 February 1924; closed 21 December 1967, demolished 1969-71), the 5300 block of Sheridan Road. Sources:
  - The main floor plan printed for Lambda Chi Alpha's 22nd General Assembly, held at the hotel on 3-6 September 1950
    (Edgewater Historical Society, `EBH-floorplan.pdf`; the assembly's date from lambdachi.org): the 1916 building a
    forked cross of four wings at 45 degrees with chamfered ends, the Main Lobby at the crossing, the Marine Dining Room
    (octagonal, with its Marine Dining Porch) in the angle facing the lake, the main entrance and auto drive on Sheridan
    Road, the Esplanade, and arrows to the "Gardens", "Tennis courts", "Mashie putting course" and "Children's
    playground" to the north; the Passaggio south from the lobby between the East and West Lounges to the tower
    building; the Beach Walk's marble dance floor along the shore with its band shell at the south end; the Ball Room at
    the tower building's east end, Berwyn Avenue along its south side.
  - "Unit No. 2" typical floor plans, 3rd-8th, 9th-11th and 12th-16th floors (EHS, `EBH-floorplan1-2000.pdf`; room sizes
    in feet give the scale, about 4.8 px to the foot): the slab about 49 ft deep with a centre bay 70 ft wide standing
    11 ft out on both faces; forked ends of two diagonal wings each; 377 ft tip to tip ("about 380 feet long and will
    average sixty feet in width", Chicago Tribune, 25 March 1923, on chicagology.com); floors 9-16 only over the middle
    202 ft, the ends stopping at the 8th floor. The 1965 ground and lobby floor plans (EHS, `EBH-plan.pdf`): the shops
    along Sheridan Road, the garage under the garden between the buildings.
  - Tribune, 25 March 1923 (chicagology): "about 177 feet distant" from the first building; "the same materials, stucco
    on tile, with red roof and tower"; the tower "lighted with a much more elaborate colored flood lighting system than
    is the cupola on the present hotel"; ten stores on the Sheridan Road frontage. Tribune, 17 October 1915: nine
    storeys proposed; Clio and other sources: eight storeys built, 400 rooms.
  - Photographs: about 1924 from Sheridan Road and Berwyn (chicagology, labelled 1915), 1928 from the lake, an aerial
    looking south with the fill for Lake Shore Drive under way (chicagology, captioned 1950; about 1951); postcards: an
    aerial of the 1920s (EHS), colour cards of about 1930-45 (the grounds and the tennis courts, by the Apartments; the
    Beach Walk; a night view with the tower's crown and the cupola floodlit red and yellow, a line of coloured lights
    along the beach and a line of lamps out on the pier: Amon Carter Museum P1976.48.720 and .721, American Colortype).
  - The Cook County air photograph of 1938-39 (ISGS, `cook1938`), read in the model's own frame: the buildings' places;
    the edge of the land and the water's edge from Hollywood Avenue to the fill at Foster Avenue (the beach about 20 m
    wide by the Apartments, widening southward to some 150 m in front of the hotel and 170 m by the fill); the pier,
    from the beach about 120 m out to the east-north-east, its outer end in the water; light rectangles south of the
    Apartments, taken for the tennis courts.
  - EHS, "Edgewater Beach Hotel and Apartments: Key dates": "1950 ... Closing of beach prior to land fill for the drive"
    (marked an estimate); "1956-04/05 giant 40 ton neon sign installed and put into operation" (the hotel's Green
    Shield, June 1956).
  - **Modelled**: the cross of 1916 (eight storeys, the wing ends a storey higher under hipped tile roofs, the cupola
    with its floodlit belvedere and flag, the canopy at the main entrance); the Marine Dining Room and its porch with a
    striped awning; the shops and reception on Sheridan Road, the West and East Lounges (its apse to the lake) and the
    Passaggio; Unit No. 2 (eight storeys at its forked ends, the middle to the 16th floor with stair towers, the centre
    to the 19th under the floodlit crown and belvedere), its foyer, the shops on Berwyn Avenue and Sheridan Road under
    striped awnings; the Beach Walk (marble floor, balustrades, lamp standards, strings of red and white bulbs, the band
    shell); the walk along the top of the beach north to the courts and its strings of lights; the pier and its lamps;
    six clay courts in two rows with nets and fences; the beach (dry sand, wet sand, a line of foam) and the lake out to
    today's shore. Close to, the windows of the faces seen from Sheridan Road and Berwyn Avenue (west and south, to the
    8th floor) are set in reveals with sills; elsewhere the glass lies flush. After dark about 58 per cent of the rooms
    lit, the public rooms and shops lit, the crown and cupola floodlit yellow with red arches and red roofs.
  - **Not drawn**: the giant neon sign on the roof (the record's "big rooftop EDGEWATER BEACH HOTEL sign"): it went up in
    April-May 1956. The painted lettering on one wing's roof on the aerial of about 1951 (seen from the north it reads
    upside down, as an air marker's letters do; illegible, perhaps "LOOP ... MILES") is not drawn either.
  - **The beach and the lake** in front of the hotel are the world's ground of June 1950: see the next section.
  - Placed (ESTIMATED, the street grid's frame, 1.2 degrees off the route's): the record's point is in the garden between
    the buildings; the cross's centre 1.5 m west and 69.5 m north of it; the tower building's south face on Berwyn
    Avenue (OpenStreetMap: Berwyn east of Sheridan Road 46 m south of the point; Sheridan Road's centre line 55 m west).
    Heights ESTIMATED: ground storey 4.3 m, main storey to 9.3 m, floors of 3.05 m; the cross and the tower building's
    ends 27.6 m to the roof, the tower building 52 m (16th floor), its centre 61 m (19th floor), its crown 73 m to the
    top of its roof. ESTIMATED also: the beach's lines (to about 5 m), the courts' places, the pier's width (3.2 m) and
    deck (1.7 m over the sand), the band shell's size. ASSUMED: the wing-end pavilions and stair towers a storey higher
    under hipped tile roofs; the pier still standing in June 1950; the walk along the beach and its posts (the night
    postcard shows only its lights); the colour, "sunrise yellow" drawn as a pale warm apricot (the colour postcards),
    cream trim, red tile ("sunset pink" was the Apartments of 1928, a separate record).
  - **For the scene's next build**: the record's tiers now hold the buildings, the Beach Walk and the gardens north of
    the cross to the courts. They drop the stand-ins the photo survey put on the hotel's own roofs (rows -11613, -11617,
    -11619, -11620, -11621, -22885 and, in the north gardens, -11595, -11596) and the townhouses on Berwyn Avenue (OSM
    210392207, 210392210) if they are in the scene; Park Tower (OSM 211426693; its podium 210392464 and tower
    211426694) and Edgewater Plaza (210391883, 210391903) on the hotel's grounds are dropped by their years already. The
    `"grounds"` (the lawns, gardens and courts east of a strip along Sheridan Road, and the beach and the lake, from the
    Apartments' south side to Berwyn Avenue) clear today's trees there: some stand on the courts and on the beach now.
    Today's roads, paths, buildings, trees, lots and fields on the fill go too (next section). The previews were rendered
    with the photo survey's stand-ins hidden.

## The lake shore of June 1950 at Edgewater (0.2.48)

From Hollywood Avenue to the fill at Foster Avenue (about a mile) the lake's edge of today is the fill for Lake Shore Drive's
extension north of Foster, made after June 1950; in 1950 the lake came up to a beach in front of the Edgewater Beach Hotel,
its Apartments and the houses north of them. The world now lays that shore instead of today's.

- **Source**: the Cook County air photograph of 1938-39 (the Illinois State Geological Survey's mosaic, `cook1938` in
  `tools/air_photos.py`), read in the Edgewater Beach Hotel model's frame (u east along the street grid, 1.2 degrees north of
  true east; v south; from the hotel's record point): at every 20-40 m of v the edge of the land (lawns and trees) and the
  water's edge (where the bright sand gives way to the water), traced by the photograph's brightness across the beach and
  checked by eye (`src/shore1950.h`, `SHORE50`). The beach is some 20 m wide by the Edgewater Beach Apartments, widening
  southward to about 150 m in front of the hotel and 170 m by the fill at Foster Avenue (the sand gathered against that
  fill, made in 1933). The fill of 1933 itself, south of v = 137 and east of a line running back south-west from u = 440,
  stays; the lake reached into a pocket between it and the beach. ESTIMATED: the lines to about 5 m (the photograph's
  0.6 m pixels, a shore that moves with the waves); the fill's edge to about 20-30 m.
- **Whether the fill had begun by June 1950**: ASSUMED not. Wikipedia (the hotel) dates the extension's fill 1951-54, and
  Lake Shore Drive's article has the Drive "extended — first briefly to Bryn Mawr ... and then in 1957 to Hollywood Avenue";
  the Edgewater Historical Society's chronology puts the "closing of beach prior to land fill for the drive" in 1950, but
  marks the date an estimate; chicagology captions its aerial of the fill under way "1950" (the leaves are out: summer
  1950 or 1951). The convention's plan of September 1950 still draws the hotel's Beach Walk on the shore. So in June 1950
  the beach of 1938-39 is ASSUMED, its width then unknown (it may have grown).
- **How it is laid** (`src/route.cpp`, `src/route.h`, `src/world.cpp`): the route's ground data is not changed. The wide
  grid's nodes within the shore's box are made 1950's as they are read (`grid_at` calls `shore1950_node`): east of the edge
  of the land, the beach; east of the water's edge, the lake's bed. The beach [ASSUMED profile]: from the water's edge, level
  with the lake's surface as the world draws it, up 1 in 20 to a berm 1.2 m over the water, level across the beach's
  middle, then up to today's ground at the edge of the land (more steeply where the beach is narrow). The bed falls 1 in 20
  from the water's edge to the depth the world lays the lake's bed at elsewhere, so that the water's edge falls just on the
  traced line, not on the grid's 25 m squares; the fill of 1933 meets the water with a bank of 1 in 5 [ASSUMED] for the
  same reason. Within the shore the lake is what lies below the drawn surface (elsewhere, below LAKE_LEVEL); the beach is
  coloured sand, wet and darker at the water's edge. Everything that stands on the ground follows it (`world_ground` reads
  the same nodes). Beyond the stretch's ends the shore of 1950 goes over into today's: over 160 m north of v = -1060
  (Hollywood Avenue, where today's shore comes back to 1950's), over 60 m south of v = 220 (the beach by the fill).
- **The far ground** (`src/sim.cpp`, `build_far_ground`): the far lake's shore is a rough line, good to a few hundred metres,
  that runs 600-700 m east of the hotel and lies under the near ground there; it is left as it is.
- **What goes** (`tools/build_scene.py`, `on_shore50`, from the same table): roads and paths whose pieces lie east of the
  edge of the land of 1950 (the Drive and its ramps are not drawn as roads anyway; Bryn Mawr Avenue east of Sheridan Road,
  OSM 51761770, 90700105, 1002631538; the Lakefront Trail and the access paths of Berwyn, Bryn Mawr, Hollywood and Foster
  Avenues; service drives 211424573, 1007421427; footways and steps), today's buildings there (the Kathy Osterman Beach
  House 211424761 and comfort station 210392456, the Hollywood Avenue breakwater light 950111567, the beach cafe
  1202940582 and 1202940583, a garage 1007421428; Horizon House 210390908 goes by its year already), stand-ins, trees, lots
  and fields. The Foster Beach House (210392211) stands on the fill of 1933 and stays. Until the scene is built again what
  stands on the fill sinks with the ground: a road there runs along the lake's bed under the water or across the beach (a
  piece of Bryn Mawr Avenue east of Sheridan Road shows on the sand), and trees in the blend at Hollywood Avenue stand on
  today's ground there.

## Oscar Mayer & Co.'s packing plant (0.2.48)

Oscar Mayer & Co.'s Chicago plant at 1241-1263 N. Sedgwick Street, beside the North Side 'L' a block north of the closed
Division station, is modelled as it stood in June 1950 by `src/oscar_mayer.cpp` (`oscar_mayer_model`, kind `oscar_mayer`).
Its record in `data/demolished.json` now says `"model"` (plan 81.6 x 66 m, the street grid 1.3 degrees off the frame's
axes) and stands on the plan's centre (41.905283, -87.637780; it was 41.905, -87.638, a guess), its tiers the plant's ground
as modelled, its top the taller chimney's 34 m (it was 50 m), its height the main block's 24.5 m (it was 36 m, the
eight-storey block of the 1950s). Triangles close to and far off: 14,565 and 668 (the far version draws the masses, the
chimneys and the windows two storeys to a pane).

- **Where it stood.** "Oscar Mayer & Co. (Inc.), 1241-1263 Sedgwick St., Chicago, Ill." (the Bureau of Animal Industry's
  directories of 1929 to 1938, on archive.org): the east side of Sedgwick Street from Scott Street north toward Goethe Street,
  back to the 'L'. On the Robinson fire-insurance map of 1886 (chicagology.com) "285 Sedgwick", the shop of 1888, stands at
  the corner of Sedgwick and Beethoven Place (later Scott Street), and the Franklin School at the corner of Division:
  the school is the courtyard building just north of Division on the 1938-39 air photograph of Cook County (ISGS,
  `IL_Cook_1938_39`), not the plant. A help-wanted advertisement gives "1241 N. Sedgwick [1 Blk. North of Division-st. L
  Stat'n.]" (Chicago Daily Tribune, 20 April 1943).
- **What stood in 1950, and what came later.** "Oscar Mayer & Brother, Chicago, planned erection of a $150,000 addition to
  their plant, including up-to-date canning, sausage making and other departments, together with additional cold storage
  space" (The National Provisioner, 15 November 1913, recalled on 12 November 1938): taken as the main block. In 1896 they
  "added a new building and another ice machine to their plant on Sedgwick street" (recalled 19 September 1936). In the
  fiscal year 1957 "a new assembly cooler, beef cooler and loading dock at the Chicago plant" (NP, 11 January 1958): "a major
  expansion of the Chicago plant of Oscar Mayer was completed late in 1957" (Industrial Refrigeration, November 1958). That
  is the windowless cold-storage block east of the 'L' and the building that spanned its four tracks (a train passing
  under it in 1985, Paul Fortini on Flickr: "several buildings built between 1885 and 1955 ... one of only a few building
  complexes that spanned over the 'L'"), the "eight-story, 650,000-square-foot factory" of 1992 (Chicago Tribune, 22 May
  1992). None of that is modelled.
- **The photographs.** (1) The plant from the 'L' about 1943 ("Present size of Oscar Mayer & Co. Chicago plant", The
  National Provisioner, 8 January 1944, p. 10, on archive.org): the main block of six storeys, its face to the 'L' a concrete
  frame with brick panels and small windows, its face to Scott Street brick piers with OSCAR MAYER & CO. in raised letters,
  a flagpole and flag at its south-west corner, a stair tower over its north-east corner; an enclosed chute down its 'L' face
  from the fifth floor to the roof of a one-storey shipping dock between it and the 'L', the dock's canopy at its south end;
  north of it a four-storey wing of concrete frame and wide windows out to the 'L', a board OSCAR MAYER & CO. on its end over
  the dock (and a poster SERVING AMERICA 60 YEARS, of 1943, left out); behind them a five-storey building and a tall dark box
  without windows on its roof. (2) The south front from Division Street, 1980 (C. William Brubaker, UIC Library, on Flickr),
  west to east: a three-storey corner building, a four-storey one under a stone cornice, a five-storey one with round-arched
  windows in its top storey, stone blocks over the piers and a fire escape, the six-storey main block with light panels at
  its piers' heads; a round brick chimney behind. (3) The corner building's front in 1930 (a truck lettered 1241 Sedgwick
  St.; calumet412.tumblr.com): OSCAR / MAYER / & CO. in white on the dark-painted ground storey under four gooseneck lamps,
  oriel windows over it. (4) The Wienermobile at the plant, 1936: a two-storey building with white trim and a fire escape, a
  tall building with round-arched windows and a painted sign, two chimneys.
- **Modelled** (metres from the plan's centre, u east along the street grid, v south): the plant from Sedgwick Street's
  line (u -40.8) to the 'L''s right of way (u 40.8, a metre clear of its structure) and from Scott Street's line (v 33) to
  Goethe Street's (v -33), less the corner on Sedgwick by Goethe, where houses stood (left to the scene).
  - *Along Scott Street*: the corner building (three storeys, 13.2 m; its front on Sedgwick buff brick with two oriels over
    the painted name and the lamps, a pressed-metal cornice on brackets; its side on Scott common brick); the four-storey
    building (15.6 m, a stone cornice band); the five-storey building (20.3 m; dark brick, pairs of windows, three
    round-arched windows with keystones in its top storey, a corbelled cornice with stone blocks over the piers, the fire
    escape down its east bay, a penthouse on its roof); the main block (six storeys, 24.5 m: five bays of brick piers with
    light heads, a window of 2.3 by 1.9 m to each (as in 1943; larger in 1980), and the raised letters across the third
    floor's head on Scott Street; the concrete frame of six bays, brick
    panels and small windows on the 'L' side; the stair tower to 27.6 m; a chimney pot, a ventilator, the flagpole and the
    flag on its roof) and the shipping dock (one storey, 5.1 m; its overhead door and canopy on Scott Street, small windows
    to the 'L', the chute's box on its roof); the chute down the main block's face.
  - *Behind*: the boiler house (two storeys) with a monitor and its chimneys, 34 m and 28.5 m; the five-storey building on
    Goethe Street (20.2 m), six flues on its roof; the four-storey wing on Goethe Street and the 'L' (16.6 m), its piers capped
    white, the board on its end, and on its roof behind the stair tower a storey of brick with the dark box over its south end
    (to 28 m, a railing and a ladder; where the 1943 photograph shows it, just right of the tower); on Sedgwick a two-storey
    building with white-framed windows over a white band.
  - *After dark* rooms light behind the windows one by one (a second shift at work: about half of the main block's, the
    wing's and the five-storey buildings', fewer of the offices on Sedgwick); the four gooseneck lamps over the name on
    Sedgwick and two lamps under the dock's canopy come on at dusk. No sign was lit.
- ESTIMATED: every position and size, from the 1938-39 air photograph, the photographs of about 1943 and 1980 and the
  addresses (Scott Street's line, v 33, is its north side, the street taken as 15 m wide; the plant's east line a metre clear
  of the 'L''s structure); every storey's height (the main block's ground storey 4.3 m and five storeys of 3.85 m); the
  chimneys' heights (the taller from the 1980 photograph, 30 to 35 m; the record's 50 m was too tall); the chute's slope and
  size; the main block of 1913-14 (the addition then planned). ASSUMED: a second shift at work in the evening (the report of
  the plant's closing in 1992 speaks of its first shift); the five-storey building on Scott Street the building of 1896; the dark box a tank house; the two-storey building on Sedgwick the one of the 1936 photograph; the second, shorter
  chimney (seen in 1936); the flag flying in 1950 (it flew in 1943); the six flues on the roof (the plant had 14 smokehouses
  in 1952, Chicago Tribune, 29 May 1952); the dock's lamps; the painted name on the corner building in 1950 (photographed in
  1930); the colours (the corner building's front buff brick; the 1930 photograph shows it light). Left out: the painted wall
  sign of 1936 (OSCAR MAYER'S Approved Brand), whose wall is not known; the lettering on the corner building's side seen in
  1980. No railway siding: the 'L' carried no freight here and the air photograph shows none.
- **The scene.** The record's tiers now cover the plant's ground north of Scott Street, where its old ones (a guess) took in
  much of the Franklin School's block south of it too. No building the scene draws now stands on the new ground, so nothing
  is to be cleared; the next main-line scene build (`tools/build_scene.py`) gives the old ground south of Scott Street back to
  the scene. Scott Street between Sedgwick Street and the 'L' is not among the scene's streets (it is a private drive today),
  so the plant's south front faces open ground.

## The Marshall Field Garden Apartments (0.2.48)

The Marshall Field Garden Apartments (1928-29), 150 m west of the 'L' south of Sedgwick station, were a stack of four boxes. They
are now modelled as they stood in June 1950 by `src/field_gardens.cpp`: the record's `model` block (`kind` `field_gardens`,
`plan_m` 80.7 x 285.4, `grid_deg` 1.49) makes it one tier of shape `model` (`MODEL_FIELD_GARDENS`). Triangles: 60,400 close, 2,560
far. Built by the Marshall Field Estate as housing of moderate rent (628 flats); Andrew J. Thomas, architect, with Graham, Anderson,
Probst & White as consulting architects (the nomination; Thomas's name alone is the usual attribution). The Town and Garden
Apartments from 1942.

- **Sources.**
  - The National Register nomination (1991, archive.org), its text and photographs (by Susan Benjamin, May 1991: the Sedgwick
    shop fronts, Hudson Avenue, the central playground, an eagle on a court's parapet, a garden doorway, a Hudson court).
  - The Architectural Forum, September 1930 (J. T. Boyd, "Opportunity in the Garden Apartment", p. 356; usmodernist.org): the
    architect's general plan with its key of four- and five-storey parts, the plans of the typical and the end buildings, and a
    photograph of the garden in 1930.
  - Photographs of 2013-14 and a postcard of about 1940 (Wikimedia Commons).
  - The OSM outlines (ways 210679566, 210679587, 210679588, 210684425, 210684500, 210684570, 210684668, 240270181).
  - Today's air photographs (the roofs' four-storey corners and the light courts), the 1938-39 air photograph, and the map's ground.
- **The plan.**
  - From the nomination: "The eight buildings facing Sedgwick and Hudson are 'H' shaped and are four and five story walk-ups ...
    Each measures 180' by 102' ... All have five stories of apartment units with the four-story section of each building topped
    by a roof garden, creating four such gardens per building. The two end buildings measure 64 x 262' ... and have three
    courtyards facing the street. The central courtyard is identical in shape and number of bays to the exterior entrance
    courtyards of the other buildings. The flanking courtyards are only four bays wide, narrower and more shallow."
  - The Forum's key puts the four-storey parts at each H building's four outer corners, beside its light courts.
  - The outlines' sizes are OSM's. OSM has two light courts filled and one passage closed (the first Sedgwick building joined
    to the north end building); the 1930 plan and today's air photographs show them open, and the model follows those.
  - The frame turns with the street grid: 1.49 degrees, fitted to the outlines' long edges.
  - Each H building is two wings across the block (31 x 20 m) joined by a range along it. A court opens to the street and
    another to the garden, each 15.8 m wide at its mouth and 21.4 m behind. A light court 10.2 x 10.4 m is in each wing's outer
    side, shared across the 5.2 m passage with the next building.
- **The look**, as the nomination gives it:
  - "red tapestry brick masonry walls"; "Rows of projecting headers form bands below the first floor sill line"; "A molded band
    of headers and stretchers also forms a band at the fourth story lintel"; "sills formed by a single row of headers".
  - "All of the roofs are flat with roof ornament projecting from terra-cotta-capped brick parapets. ... the figure of a horse
    surrounded by a circular band is set in the center of sand-colored molded concrete panels projecting above the roof line
    ... In the center of each entrance courtyard, the design of an eagle ... projects above the roof line."
  - "The central courtyard entrance to each building is surrounded by limestone moldings with a capital in the shape of an
    abstracted bird topping a 3/4 rounded pilaster on each side of the door. Stone in a twisted cord pattern forms the arch.
    The side courtyard entrances are formed by an arch of stretchers capped by a semi-circular hoodmold." From the garden:
    "bricks radiate out from the arched opening to a rectangular hoodmold reminiscent of a Tudor arch."
  - "Twenty storefronts or offices open onto this street" (Sedgwick): two on each wing's end there and on each end building's
    end.
  - "the sunken central playground, which is accessed by brick and wrought iron arched gates. On the west side of the
    playground is a brick arcade."
  - The parapets' zig-zags of lighter brick and the stepped parapet about each horse panel are from the photographs of 2013-14.
  - No fence: it was added in the late 1960s.
- **The garden** follows the Forum's photograph of 1930: the central walk between clipped hedges, lawns to the buildings, shrubs
  along their walls, trees along the walk. The H buildings' courts and light courts are lawn, with walks to the doors. The
  street courts have raised beds, and on Hudson Avenue low walls of pierced brick ("Some of the exterior entrance courts have
  low brick walls with brickwork in a pierced geometric pattern").
- **Close to**:
  - Windows are cut through the walls (glass set back behind reveals, a header sill, a meeting rail) on the fronts seen from
    the streets and along the garden: the street fronts, the H buildings' street courts, the wings' and end buildings' fronts
    on the garden.
  - In the garden courts, the end buildings' side courts, the light courts and passages, and over the corners' roofs, the panes
    lie on the wall; the doorways are still cut through.
- **Far off**: the masses, and a strip of glass to each storey of the larger fronts.
- **After dark**: the flats light one by one as the scene's flats do. The stair halls, the doorways' fanlights and the shops
  light early, and the courts' middle doorways have a lantern each side.
- **The landmark's point** is no longer the blocks' middle. The map's ground has a hollow 1.2 m deep over the sunken
  playground, and the block, stood on its middle, was sunk with it. The point is now level ground 27 m east and 45 m north of
  the middle (41.908272, -87.638784); the model is drawn about the middle from there (`OU`, `OV` in the code). The name board
  stands over that point, 50 m from the middle, at 18.5 m.
- **The record's ground tiers** are now four: the two ranges of H buildings and the two end buildings, each as large as its
  outline turned with the grid. They still clear today's eight outlines from the scene. No other scene building stands in the
  block, so the scene needs nothing more cleared.
- **ESTIMATED.**
  - Heights from the photographs' proportions:
    - storeys 3.0 m, the first floor 0.9 m up;
    - the roofs 15.9 m (12.9 m at the corners), the parapets 17.0 m (13.9 m), the horse panels to 18.45 m;
    - the shop storey to 3.9 m, the band over it 3.95-4.25 m, the moulded band 12.45-12.9 m.
  - The windows 1.1 x 1.7 m, and their bays (six across a wing's end, eight across a court's back, as the nomination counts
    them; elsewhere from the photographs).
  - The courts' steps and porches' sizes from the outlines. The colours from the photographs of 2013-14.
  - The playground: 18 x 42 m and 0.4 m deep (the floor no lower than the map's ground in its hollow allows). It is placed at
    v = -24 to +18 m, between the 1929 plan (centred on the old Schiller Street line, +-22 m) and the hollow, which lies about
    5 m north.
- **ASSUMED.**
  - The eagles in the street courts only, not those to the garden.
  - The garden courts' doorways all in the radiating style.
  - A doorway in the middle of each end building's garden front (the 1930 photograph shows one at the walk's end).
  - Stair bulkheads on the roofs.
  - Planters on the roof gardens.
  - The arcade's form: three round arches over the passage from Hudson Avenue, with a flat roof.
  - The swings, slide and sand box.
  - The shops' signs and awnings.
  - Cream sashes.
  - The pierced walls on the Hudson courts only.
  - The trees: some 45, 11-14.5 m tall after twenty years, in leaf whatever the date (the landmark is built once).

## The Bryn Mawr and Belle Shore Apartment Hotels (0.2.48)

The pair of apartment hotels that face each other across Bryn Mawr Avenue a block east of the 'L''s Bryn Mawr station, until now
boxes, are modelled as they stood in June 1950 by `src/bryn_mawr.cpp` (MODEL_BRYN_MAWR, MODEL_BELLE_SHORE; the records'
`"model"` blocks in `data/prominent.json`). The Belle Shore's Winthrop front faces the tracks 70 m off, the Bryn Mawr's alley front
120 m, over the one-storey shops between; from the train they stand at the end of the view down Bryn Mawr Avenue. Triangles,
close and far: the Bryn Mawr 22,200 and 510, the Belle Shore 16,100 and 200.

Sources:
- The National Register nomination of the Bryn Mawr Avenue Historic District (Daniel Bluestone, December 1994; listed 20 April
  1995), archive.org `NationalRegisterNominationsForChicago/BrynMawrNrNom`:
  - "Bryn Mawr Avenue Apartment Hotel, 5550 N. Kenmore Street and 1033-1051 Bryn Mawr Avenue. Date: 1927. Architect: Levy &
    Klein. Use: Apartments and Stores. Number of Stories: 12. Materials: brick, terra cotta, reinforced concrete. Architectural
    Style: Late Gothic Revival." "developers Vincent Marzano and Alexander L. Levy built a twelve story building, 100 feet by 150
    feet ... 231 one, two and three room apartments ... nine stores along the entire Bryn Mawr Avenue front. The building's main
    entrance and lobby was located on Kenmore ... A prominent cornice over the storefronts visually supported the soaring
    buttressed piers. The crenellated roof-top complemented the battlements of the adjacent Manor House. The Bryn Mawr Apartment
    Hotel rose straight up from the lot line" ($1,675,000).
  - "Belle Shore Apartment Hotel, 1062 Bryn Mawr Avenue. Date: 1928-1929. Architect Koenigsberg & Weisfeld ... Number of Stories:
    8. Materials: brick and terra cotta. Architectural Style: Art Deco." Max Malter's "eight story building with 138 one-room
    kitchenette apartments, and eight stores"; "the Belle Shore combined a broad palette of green, cream, gold and black terra
    cotta with cream colored brick ... The storefronts were topped by an Egyptian style frieze while papyrus motifs, lightning
    bolts, and Art Nouveau style figures appeared on the upper facade, which rose directly above the lot line."
- Curt Teich linen postcards (Newberry Library, on archive.org): "Belle Shore Apt. Hotel", 2B-H239, 1942 (`nby_2BH239`): BELLE
  SHORE APT HOTEL in red letters along the parapet of the Winthrop front, facing the 'L'; a vertical sign at the corner of Bryn
  Mawr and Winthrop; the green ground and second storeys, cream brick over them with green panels between the windows; striped
  awnings over two shops. "The Bryn Mawr", 0B-H717 (`nby_0BH717`; dated 1940 by the library, but its back names the subway, open
  1943, and the postal zone "Chicago 40", 1943): a vertical sign BRYN MAWR HOTEL at the corner of Bryn Mawr and Kenmore, the
  white terra-cotta ground storey with shops along both fronts, Gothic niches on the piers of the second storey, the
  crenellated crown with pinnacles. The card's colourist painted the brick red; the photographs show buff brick.
- The Chicago Landmark plaque (both designated 6 November 2002): "The white terra-cotta and brick exterior is a combination of
  modern influences and stylized Gothic Revival ornament. Vertical piers and recessed spandrels emphasize the building's height,
  while terra cotta arches, niches, and shields allude to European traditions in architecture." The City's designation report
  could not be fetched (the City's server refuses automated requests).
- Photographs: raddoc1947.com (June 2019, both, with the plaque); Wikimedia Commons (the Belle Shore, 2004 and 2019, including
  two views from the 'L' platform); Jyoti Srivastava's blog (2009 and 2011: both seen from the 'L' at Bryn Mawr, details of the
  frieze and the figures); Teemu008 on Flickr (the Bryn Mawr from Kenmore, 2013); the Edgewater Historical Society's tour of 2004
  (the Belle Shore's brochure; its terra cotta "in the Northwest Terra Cotta Company registry").
- OpenStreetMap: way 210391950 (The Bryn Mawr) and way 210390940 (The Belle Shore), both laid on the street grid 1.3 to 1.5
  degrees off the frame's axes.

- **The Bryn Mawr Apartment Hotel** (Levy & Klein, 1927-28), 5550 N. Kenmore Avenue:
  - *The plan*: a U (OpenStreetMap), the front block 45.1 m along Bryn Mawr Avenue and 13.6 m deep, the wings along Kenmore (13.5
    m) and the alley (11.4 m, its alley side stepping in 2.9 m 16.1 m back from the avenue) round a court 17.3 m wide open to the
    south.
  - *The street fronts* (Bryn Mawr Avenue and Kenmore) and the alley side of the front block: buff brick from the shops' cornice
    up; corner bays edged in white terra-cotta quoins, long and short, with diamonds of brick between their windows and low
    battlements over them; between them bays of paired windows (triple on Kenmore) recessed between the piers, an X of brick in
    each spandrel, and bays of single windows; white shields under the second storey's windows; Gothic niches (a corbel, a
    shadowed recess between shafts, a gable and a finial) on the piers beside the recessed bays at the second storey and
    either side of the Kenmore entrance's bay at the second and eleventh; the crown a parapet with a white coping, a raised panel
    of white terra cotta with blind lancets over each recessed bay and pinnacles beside it; over the Kenmore front's middle a
    screen of five tall arched openings with domed caps on its end piers.
  - *The ground storey*: nine shops along the avenue and three on Kenmore between white terra-cotta piers on granite, plate
    glass and transoms in bronze, sign bands, under the cornice with its row of rosettes; the entrance on Kenmore, bronze doors
    in a recess, a flat canopy with lamps under its edge.
  - *The back*: the alley wing, the court and the wings' ends in grey-brown common brick with bands at the sills, plain windows;
    a penthouse over the alley wing's end (seen from the 'L'), the elevators' penthouse behind the screen.
  - *After dark*: the rooms one by one (about 60 per cent), the shops at dusk, the canopy's lamps and the BRYN MAWR HOTEL sign.
  - ESTIMATED from the views from the 'L' platform and the photographs (storeys of 3.0 m against the alley front's 16.1 m): the
    shops and their cornice 5.3 m, eleven storeys of 2.99 m, the roof 38.2 m, the street fronts' coping 39.8 m, the back walls'
    38.8 m, the crown's panels to 41.2 m and pinnacles to 41.7 m, the screen to 42.4 m and its domes to 43.8 m, the penthouses
    to 42.0 and 41.6 m; the bays' widths and number (counted on the photographs; the north front fifteen bays, Kenmore nine);
    the windows' sizes; the entrance's place on Kenmore (near the court's line). ASSUMED: the brick's colour in 1950 (buff,
    darker than today's cleaned brick); the court's walls and the wings' ends, which no photograph found shows; the canopy over
    the entrance (today's may be later than 1950); the shops' fronts as plate glass in bronze; the screen's openings open to the
    sky.
- **The Belle Shore Apartment Hotel** (Koenigsberg & Weisfeld, 1928-29), 1062 W. Bryn Mawr Avenue, at Winthrop:
  - *The plan*: 44.7 m along Bryn Mawr Avenue by 20.2 m along Winthrop (OpenStreetMap), a shallow light court in the north
    wall, the alley on the east.
  - *The fronts* (Winthrop and Bryn Mawr Avenue): cream brick over a ground and second storey of mottled green terra cotta (green
    and cream blocks) on a black plinth; on Winthrop three bands of green terra cotta round triple windows, their spandrels fluted
    with a small gold ornament, the third carried up through the eighth storey under a crest, then single windows under green
    hoods (a papyrus bundle between scrolls) between groups of vertical ribs in the brick; on Bryn Mawr Avenue a corner zone of
    single windows, three bands of paired windows, the crest's band, ten more bands; the eighth storey over a green stringcourse
    on brackets; a green band, a cream frieze ribbed between green roundels (a cream fan in a green ring), the green-and-gold
    winged panel near the corner on both fronts, the green coping; the elevators' penthouse on the roof.
  - *The base*: shops between green piers, plate glass and transoms in dark frames, two striped awnings (the postcard); the
    Egyptian frieze of gold terra cotta over them, lotus fans and tasselled pendants under a black fillet, a cartouche of green,
    gold and red over the piers; the entrance at 1062 in an arch of green, black and salmon rings, wooden doors under a band of
    blue with gold wings, a sunburst of gold and red rays round the number; figures of women with raised arms between vases of
    roses beside the second storey's single windows; a side door to the hotel at the north end of the Winthrop front.
  - *The back*: the north side and the alley side in a plainer cream brick with plain windows and the green coping.
  - *After dark*: the rooms one by one (about 60 per cent), the shops at dusk, the lobby's doors, and the signs.
  - ESTIMATED from the views from the 'L' platform (storeys of 2.95 m against the Winthrop front's 20.3 m): the shops 4.9 m, the
    second storey to 8.3 m, the stringcourse 23.05 m, the band 26.1 m, the frieze to 27.35 m, the coping 27.7 m, the penthouse
    30.4 m; the bays' positions on Winthrop (measured on the photographs) and on Bryn Mawr Avenue (counted, fourteen bands); the
    entrance's place (1062 lies west of the front's middle: 18.9 m from Winthrop); the shops' divisions. ASSUMED: the back walls;
    the second storey's windows under the bands; the side door; the awnings' places (the postcard shows two, not where).
- **The signs** (ASSUMED as they stood in 1950, from the postcards of 1942 and of the 1940s): BELLE SHORE APT HOTEL in red letters
  along the parapet over Winthrop, facing the 'L', in red lamps (neon) after dark; the Belle Shore's vertical sign at the corner
  of Bryn Mawr and Winthrop (dark green with lamp letters, as the sign restored there today; the postcard paints it blue); the
  Bryn Mawr's vertical BRYN MAWR HOTEL at the corner of Kenmore, dark with lamp letters. Whether each was still up in June 1950
  and lit is not known; they are drawn so. None of today's signs (the restaurants', AFFORDABLE LAKEFRONT STUDIOS on the alley
  front's parapet) belong to 1950.
- The records: the Bryn Mawr's height is now 39.8 m to the coping and its top 43.8 m (they were 42 and 44 m), its walls buff
  (they were red-brown, after the postcard's colourist); its ground tiers the front block and the two wings, so the court is
  left open. The Belle Shore's height is 27.7 m and its top 30.4 m (they were 28 and 30 m); its plan 44.7 by 20.2 m (it was 45 by
  21 m). The name boards move to the new tops.
- Scene buildings: none of today's scene buildings stand inside either footprint (the hotels' own outlines on OpenStreetMap, ways
  210391950 and 210390940, are already left out under the records' tiers, and stay out under the new ones); nothing more needs
  clearing when the main line's scene is built again.

## The Board of Trade, the Chicago Temple and the LaSalle-Wacker Building (0.2.49)

Three towers of the Loop, until now stacks of boxes, are modelled as they stood in June 1950 by `src/lasalle_towers.cpp`
(`lasalle_towers_model`; the kinds `board_of_trade`, `chicago_temple` and `lasalle_wacker` in `tools/build_skyline.py`). Their
records in `data/skyline.json` now stand on OpenStreetMap's outlines and carry a `"model"` block; their tiers follow the models
(what their ground clears, where their name boards stand). Triangles close to and far off: the Board of Trade 32,836 and 1,842;
the Chicago Temple 13,031 and 1,709; the LaSalle-Wacker Building 24,010 and 1,626. Far off (beyond the near skyline's 4.5 km)
each is its masses, its window strips as panes over four storeys at a time (lit or dark after dusk as a block of rooms) and its
lit top; no ornament. Close to and far, the faces the research says were floodlit are surfaces a lamp lights (a normal of
length 2, gfx.h), on once it is properly dark (a lamp's threshold of 150, as the skyline's floodlit tops), their light a little
brighter just over the setbacks the lamps stood on.

- **The Chicago Board of Trade Building** (Holabird & Root, 1929-30; Hegeman-Harris, builders), 141 W. Jackson Boulevard at
  the foot of LaSalle Street, about 885 m down LaSalle Street from the 'L' on Lake Street and 100 m north of the southbound
  trains' 'L' on Van Buren Street. Sources: the National Register's nomination (1977; archive.org,
  NationalRegisterNominationsForChicago/ChicagoBoardOfTradeNrNom); the Commission on Chicago Landmarks' report (2004; archive.org,
  CityOfChicagoLandmarkDesignationReports, ChicagoBoardOfTrade); Wikipedia's account of the building; Chicagology
  (skyscrapers003: the Chicago Tribune of 14 March 1929 and 4 May 1930, the model of the building and a photograph down LaSalle
  Street of 1930, the Bross Browne real estate map of 1928); a postcard of about 1930-45 looking south on LaSalle Street
  (Wikimedia Commons, accession no. 06_10_013442); photographs of 2008 to 2016 (Commons); OpenStreetMap's outline
  (way 28951633) and its building parts (ways 685519267, 685519269, 685519270, 1425860168); Esri's World Imagery (the roofs from
  above, to place the wings, the setback and the tower).
  - "At the rear half of the edifice's 9-story base is a 36-story tower which is flanked on the front by two projecting wings
    which rise 13 stories above the base, thus creating a setback effect" (the nomination); "This creates a deep setback above
    the base of the north facade ... Small setbacks edged with Art Deco-style geometric ornament define the upper floors of the
    tower. Many spandrels are covered with dark terra cotta, which contrasts with the gray limestone sheathing" (the landmark
    report). "The first floor is clad with smoothly finished red granite while upper floors are covered with gray Bedford
    limestone. A broad band of stylized geometric ornament carved in limestone separates the lower granite and upper
    limestone. ... a series of tall windows which suggest the dominant volume of the six-story trading room ... Above these
    windows are inscribed the words 'Chicago Board of Trade.' At either side of the inscription are two highly stylized bovine
    heads in high relief. Directly above the inscription is a clock face flanked by relief sculptures, designed by Alvin Meyer,
    of two hooded figures ... A relief of an eagle is perched above the clock face" (the report). The clock 13 ft across, the
    hooded figures repeated "at the uppermost corners of the central tower, just below the sloping roof", a "copper pyramid
    roof" and Ceres, "6,500 pound, 31 ft tall aluminum statue by sculptor John H. Storrs ... holding a sheaf of wheat in the
    left hand and a bag of corn in the right" (Wikipedia). Storrs: "The vertical lines of the building itself are retained in
    the lines of the statue ... The outline of a woman's figure is suggested rather than rendered exactly" (Tribune, 1930).
  - *The plan.* OpenStreetMap's outline of the complex takes in the annexes of 1980 (south) and 1997 (east, over the stub of
    LaSalle Street); the 1930 building is its north part, 52.5 m on Jackson Boulevard (172 ft; Wikipedia gives a site of 174 by
    240 ft) by 57.2 m, its south-east corner taken from way 685519269 and its south-west at the jog where the annex of 1980
    overhangs Sherman Street (Financial Place). The wings 19.0 m wide at the front corners and 33.6 m deep, the deep setback
    between them 14.4 m wide; the tower 38.4 m wide behind them, 23.6 m deep, its rear face on the rear wall; its top stage 35.4
    by 13.8 m under a hipped roof whose ridge is about 6 m long (the orthophotograph and the building parts agree within a
    metre or two; photographs from the north show the roof nearly as a pyramid).
  - *Drawn:* the base's front of nine bays: granite piers and shop fronts, the entrance in the middle bay (revolving doors
    under a transom, a lamp either side), the carved band, the 2nd and 3rd floors' windows two storeys high in each bay, the
    trading room's nine tall windows with mullions, transoms and carved slip sills, the band over them, CHICAGO BOARD OF TRADE
    between the bull's heads, the clock between the hooded figures with the eagle over it; the sides the same at the trading
    room's 115 ft and offices behind; the wings and the tower in limestone piers with the windows in strips, single windows in
    the stone and pairs in recessed strips with carved dark spandrels; the setbacks' parapets with stepped Art Deco blocks; the
    attic's carved panels and the hooded figures at the top's corners; the roof in seams; the stepped pedestal and Ceres, a
    fluted figure flaring at the hem, the sheaf (west) and the bag (east).
  - *After dark:* the offices light one by one (about a fifth of them; the trading room, empty after the close, few), the shops,
    the entrance's lamps and the clock's dial at dusk; the setbacks floodlit upward (the deep setback over the base, the
    tower's faces over the wings and beside them, the three upper stages) and Ceres lit, by the skyline's rule: floodlit if the
    research says it ever was. Wikipedia: "At night, the setbacks are upwardly lit by floodlights, further emphasizing the
    structure's vertical elements" (its use in 1950 not found; the old record noted it dimmed in the war). Lit since 1930 is
    not shown; ASSUMED for 1950.
  - ESTIMATED: every height but Ceres's top (the granite 5.0 m, the band to 6.4, the trading room's windows 15.0-31.6, the
    base's top 37.6, the wings 81.8 and their inner blocks 88.6, the tower's setbacks 129.4, 139.6 and 149.8, its parapet
    162.4, the ridge 171.0, the pedestal 171.0-175.0); the wings', the setback's and the tower's plan (from the building parts
    and the orthophotograph); the inner blocks two storeys over the wings (the orthophotograph shows them higher; their height
    a guess); the window counts and widths (photographs); the setbacks' depths (1.6-1.7 m); the clock group's and the figures'
    forms; Ceres's proportions. ASSUMED: the sides' tall windows like the front's along the trading room; the entrances on
    LaSalle Street and Sherman Street at the middle of each side; the rear's windows (the Postal Telegraph Building stood
    behind in 1950; its height unknown); the roof's copper weathered a dark gray-green; the pedestal's stone; the clock's dial
    lit (Bisnow's report "Board of Trade Lights Clock for First Time in 40 Years", its headline only, read in a search); the
    floodlighting in use in 1950.
- **The Chicago Temple Building** (Holabird & Roche, 1922-24), 77 W. Washington Street at the south-east corner of Clark
  Street, the First Methodist Church's (the First Methodist Episcopal Church's until the union of 1939), its spire 325 m south of
  the 'L' on Lake Street, seen down Clark Street from the trains. Sources: Wikipedia; the church's timeline (chicagotemple.org,
  2024: the cross installed 6 October 1923 and "officially lit by President Calvin Coolidge" on 7 December 1925, the Turner
  Memorial Chimes dedicated 21 April 1935, the tower parsonage completed January 1950, the Chapel in the Sky dedicated 28
  December 1952); the church's card of about 1951 (archive.org, il062jtanis): "Its spire, floodlighted at night, is an impressive
  sight. The chimes are heard throughout the downtown area. The 'Sky Parsonage' has recently been completed. The 'Sky Chapel' is
  now under construction"; the Chicago History Museum's article on its hundred years (2024); a postcard of about 1930-45, "The
  Chicago Temple Building by Night" (Commons, accession no. 06_10_013398); photographs of 2006 to 2018 (Commons); OpenStreetMap's
  outline (way 137060374, 25.3 by 56.0 m: 83 by 184 ft); Esri's World Imagery (the spire's centre 12 m behind the Washington
  Street front, by its lean against the neighbours').
  - *Drawn:* the office block of 21 storeys: the shops on both fronts under the church's name, the offices' entrance on
    Washington Street, the church's portal on Clark Street under a pointed arch of three orders, the 2nd floor's pointed
    windows; pairs of windows between piers running up unbroken, a shaft on each pier and a sunk pointed panel in each
    spandrel, sills; a string course over the 19th floor, the 21st floor's windows pointed; the parapet of blind arcading
    with a pinnacle over each pier and tall ones at the corners; the lot lines' walls of brick with a column of windows at
    each end. The tower: its first stage 18.6 m square with buttressed corners, pinnacles and two tall louvred lancets to a
    face, a gable over each; the second (the parsonage, three floors of paired windows) 14.6 m square, gabled, flying buttresses
    from the first stage's pinnacles; the octagonal lantern, its eight tall louvred openings with a mullion and a quatrefoil,
    gables and pinnacles, flying buttresses from the second stage's pinnacles; the octagonal spire with crockets up its edges,
    bands and two tiers of lucarnes; the cross.
  - *The bells.* The chimes of 1935 rang from the lantern, "the old bell tower" in which the Sky Chapel was built in 1952 (at
    about 400 ft). Their height for the game's bells (`SKYLINE_CHURCH`) is now 122.0 m, from the record's `belfry_m` (a field
    `tools/build_skyline.py` now reads for a landmark modelled in its own right), in place of six tenths of the cross's height
    (103.9 m, in the tower's first stage).
  - *After dark:* the offices one by one, the shops and the portal's lamps at dusk, the parsonage's windows more of them; the
    lantern and the spire floodlit (sourced, about 1951) and the second stage's upper part with them; the cross lit (sourced,
    from 1925) as a lamp from mid-dusk.
  - ESTIMATED: every height but the cross's top (173.1 m, 568 ft): the cornice 11.6, the string course 72.8, the main roof
    80.0, the tower's stages 97.0 and 113.0, the lantern's top 131.0, the spire's tip 170.6; the stages' widths and the
    lantern's (10.4 m across its faces) from photographs; the tower's place (the orthophotograph); the window counts (four
    pairs on Washington Street, ten on Clark Street). ASSUMED: the portal's place (the 3rd bay from Washington Street) and the
    offices' entrance's (the 2nd bay on Washington Street); the name over the shops as FIRST METHODIST CHURCH; the lot lines'
    brick and their windows; the first stage's lancets louvred (machinery behind); the floodlights' reach (the second stage's
    upper part, the lantern and the spire).
- **The LaSalle-Wacker Building** (Holabird & Root with Andrew Rebori, 1929-30), 221 N. LaSalle Street at the south-east corner
  of Wacker Drive, 80 m north of the 'L' on Lake Street, its tower over the trains between Wells and Clark Streets. Sources:
  Wikipedia (41 storeys, "Clad in limestone and granite", "When built, the beacon on the top of the building could be seen from as
  far as 200 miles", "upwardly lit at night"); WBEZ's "What's that building?" (30 November 2026): "H-shaped with two deep
  interior window wells", "a slender upper tower" set "between two lower shoulders", "carved black panels" between the window
  bands, "There was a lighted beacon on the roof", first illuminated one day after the Palmolive Building's; the Council on
  Tall Buildings (skyscrapercenter.com: 512 ft); the Archie family's photograph of 1950 (Commons, 1950+A003010: a mast on the
  top); photographs of 2016 (Commons); OpenStreetMap's outline (way 124873924, 42.2 by 45.1 m); Esri's World Imagery (the H,
  the wells and the tower from above).
  - *Drawn:* the granite base of three storeys over the lot, its shop windows and the 2nd and 3rd floors' windows, the entrances
    on Wacker Drive (the middle bay) and on LaSalle Street, tall, a steel grille over the doors, lamps either side; the wings
    along the lot's east and west sides, the wells open to the north and to the south between them, the central bar; the piers
    running up unbroken and the windows in bands between with carved black panels (a chevron in each); the tower on the bar
    over the wings' inner edges, its top two storeys carried up in the middle of each face with the corners stepped back and a
    pier rising free at each; the parapets with carved panels; the beacon on a steel stand, its lamp's drum, the mast over it
    with a red lamp.
  - *After dark:* the offices one by one, the shops and the entrances at dusk; the tower floodlit over the wings' roofs and at
    its top, and the beacon lit (a warm white drum), by the skyline's rule; 1950 not verified, ASSUMED.
  - ESTIMATED: the H's parts (the wings 15.3 m, the wells 11.6 m wide, the north well 12 m and the south 17 m deep), the tower's
    plan (18.0 by 16.0 m) and every height but the parapet's (the base 14.6 m, the wings 80.8, the tower's top storeys from
    147.4; the parapet 156.1 m, 512 ft, sourced); the window counts. ASSUMED: the beacon's form (a lamp's drum on a short steel
    stand; the mast to 165.5 m, the height of today's antenna, 543 ft) and its red lamp; the floodlighting's reach; the
    entrances' places; the base's granite a mid-gray.
- **Positions.** The Board of Trade's record stood 19 m south of the 1930 building's middle (its old ground 73 m deep reached
  over the annex's site), the Temple's 2 m off, the LaSalle-Wacker's 3 m east; all now stand on OpenStreetMap's outlines
  (41.87779, -87.6322818; 41.8828592, -87.6306146; 41.8865139, -87.6320028), the street grid turned 0.84, 0.51 and 0.46 degrees.
  None is moved off the tracks by `tools/build_skyline.py`.
- **The scene.** No building of today's scene stands on the three landmarks' new grounds, so none needs taking out. The Board of
  Trade's outline on OpenStreetMap (way 28951633) takes in the annexes of 1980 and 1997, so it stays left out whole, and the
  annex's site behind the 1930 building (the Postal Telegraph Building's ground in 1950) stays nearly empty (one stand-in);
  the Postal Telegraph Building is not in the scene. Two ways that the LaSalle-Wacker's old, larger ground left out are no
  longer under it when the main line's scene is built again: OneEleven (way 124865463, 2014) and The Concourse at 203
  (way 145208577, 203 N. LaSalle Street); `tools/build_scene.py` treats them as it treats any later building on its own
  (dropped, or a stand-in where the 1938 air photograph shows the lot built up).

## The Straus Building (0.2.49)

The Continental Companies Building, built as the Straus Building (1924), 310 S. Michigan Avenue at the south-west corner of
Jackson Boulevard, until now a stack of boxes, is modelled as it stood in June 1950 by `src/straus.cpp` (`straus_model`; the
kind `straus` in `tools/build_skyline.py`). Its record in `data/skyline.json` now stands on OpenStreetMap's outline and
carries a `"model"` block; its tiers follow the model (what its ground clears, where its name board stands). Triangles close
to and far off: 27,904 and 2,420. Far off (beyond the near skyline's 4.5 km) it is its masses, the windows as panes of three
storeys each (lit or dark after dusk as blocks of rooms), the cornices, the tower's colonnade, four courses of the pyramid,
the bison, the drum and the beehive; close to, every storey's windows with their reveals, the base's stonework, shops and
entrance, the cornices' modillions and dentils, the colonnades' columns, the urns, the pyramid's seventeen courses, the
beehive's bronze bands and ribs. It stands about 70 m east of the Wabash Avenue 'L' (its west wall from the northbound track
at Jackson Boulevard); from the trains its west wall and the tower's crown show over the buildings along Wabash Avenue.

- **The building** (Graham, Anderson, Probst & White, the last design of Pierce Anderson; built 1923-24 for S. W. Straus &
  Co., bond dealers; the headquarters of the Continental insurance companies from 1943; Britannica Centre 1980-2004, the
  Metropolitan Tower's flats since). Sources: the Commission on Chicago Landmarks' report on the Historic Michigan Boulevard
  District (2002; on archive.org, CityOfChicagoLandmarkDesignationReports: building 28, and its pages on the district's
  lighting); The Architectural Forum, September 1924, plate 44 (the photograph; the typical, ground and basement floor
  plans; archive.org, usmodernist-AF-1924-09); Stone, July 1925, "New Towers of Stone in Chicago" (quarriesandbeyond.org);
  G. A. Danzer, "History Between the Hotels", Perspectives (American Historical Association), December 2002; the Chicago
  Tribune of 30 November 1922 and 22 November 1924 and the photographs of 1924 and 1928 (Chicagology, skyscrapers042);
  Wikipedia's "Metropolitan Tower (Chicago)" and the building's own site (310mettower.com); photographs of 2008-2016
  (Wikimedia Commons, Category:Metropolitan Tower (Chicago)); the Cook County orthophotographs of 2016 and 2018 (Illinois
  State Geological Survey, IL_Cook_2016 and IL_Cook_2018); OpenStreetMap's outline (relation 17414022: outer way 127107025,
  the light court's inner way 1268173425), 52.8 m on Jackson Boulevard by 48.3 m on Michigan Avenue.
  - "This massive structure takes the form of a hollow square, built around the site, with an inside light and air court
    entirely surrounded by offices. This main shaft of building is twenty-two stores [sic] high and carries a ten-story
    tower on the Michigan Avenue side... The first five stories are faced in Select Buff Indiana Oolitic Limestone and the
    balance, including the tower in Variegated Indiana Limestone" (Stone, 1925). "Clad in Indiana limestone, with a cornice
    in line with the Railway Exchange and McCormick Building... and a base of Roman arches"; "the glass beehive - supported
    by four bison heads - that crowns the pyramid"; "The building's three-story tall, arched main entrance was adorned with
    medallions by sculptor Leon Lentelli... The ground level was remodeled in the 1940s, and the Banking Room eliminated";
    its tower "is set back on two sides from the building's base" (the Commission, 2002). Wikipedia gives the stepped
    pyramid 40 ft and the glass beehive 20 ft, four bison of limestone carrying it and the carillon's four bells just under
    it, and says the base "has been altered from its original design", rectangular openings having replaced the giant arches
    on Michigan Avenue and Jackson Boulevard; "the 40-foot limestone pyramid" (310mettower.com).
  - *The base*: storeys 1 to 4 of rusticated select buff limestone on Michigan Avenue and Jackson Boulevard, its cornice
    with dentils over the fourth storey: seven bays on Michigan Avenue and eight on Jackson Boulevard, a shop in the ground
    storey of each (bronze frames, transoms, an awning over every other one), over it the arcade's opening and in the fourth
    storey a pair of small windows; the main entrance in the middle of the Michigan Avenue front (the Forum's ground floor
    plan), its doors under a bronze screen with the lobby lit behind it and a bronze lantern either side; a second entrance
    on Jackson Boulevard where the plan's public corridor reaches it.
  - *The shaft*: storey 5 under a band; on the two street fronts sixteen and seventeen bays of punched windows; on Michigan
    Avenue a wing of four bays at either end and between them the tower's face of eight bays rising unbroken to the tower's
    belt course; on the wings and along Jackson Boulevard storeys 6 to 17, a band, the 18th, the colonnade of the 19th and
    20th (a tall window to each bay between engaged columns), the 21st, the main cornice on its modillions and over it the
    attic with its row of sunk panels and its sloping cap; over the two wings of the Michigan Avenue front the attic is a
    storey of its own under a low hipped roof (the orthophotographs), a flagpole on each (the photographs of 1924 and 1928).
    The alley's wall and the wall over the Karpen Building to the south (seven storeys, 76 ft, against the base) are brick
    with punched windows, the south wing's face over the Karpen limestone; the light court's walls brick, its skylight over
    the old banking room.
  - *The tower*: 23.2 m on Michigan Avenue by 19 m, its east face the front's, its west face over the light court's east
    wall; three storeys over the main cornice, the belt course, the colonnade of two storeys (eight bays on the long faces
    and six on the short between corner piers, the tall windows between engaged columns), the entablature, an attic storey
    with an urn on each corner, the set-in attic of two storeys and its cornice; the pyramid's base, a band of small vents
    with antefixes along its top; the stepped pyramid of limestone in seventeen courses; on its top the pedestal and the
    four bison at its corners facing out along the diagonals, the drum of the bells open between its piers, and the beehive:
    a skep of glass between bronze bands, 4.2 m across and 6.2 m high, its bronze ribs, a finial.
  - *After dark*: the offices' windows (about a quarter of them), the shops and the lobby at dusk, the lanterns; the stepped
    pyramid, its base, the pedestal, the bison and the drum floodlit once it is properly dark, in the stone's own colour in
    lamplight; the beehive's glass glowing warm white from within, and in it a searchlight's lens toward each point of the
    compass, by the rule the skyline's towers follow in `tools/build_skyline.py` (lit if the research says it was floodlit
    or carried a beacon at some point, 1950 not verified). "The roof of the Blackstone Hotel was lined with ornamental globe
    light standards, and the stepped lantern of the Straus Building was bathed in colored light and its ornamental glass
    beehive included a flashing beacon", lighting "created as part of the original design" (the Commission, 2002);
    "Searchlights, which beamed in all directions from the beehive, were replaced in 1954 by a blue light. The stepped
    pyramid remains floodlit." (the same); "Originally there were four beacons sending streams of light on the four compass
    points, but since 1954 a more sedate blue light has been used. At night, when the ornament was lit, the building as a
    whole resembled a lighthouse." (Danzer, 2002); "a glass enclosure, shaped like a beehive, which originally housed
    beacons pointing to the four points of the compass", replaced in 1954 "by the present intense blue light" (Chicagology).
    The blue glass box and its six 1000-watt lamps (Wikipedia, after the Tribune of 15 November 2007) date from 1954 and are
    not drawn. The beams themselves are not drawn (the skyline's meshes are opaque), nor the flashing. `FLOODLIT` in
    `src/straus.cpp` turns the floodlighting and the beacons off.
  - *Heights.* The photographs of 1924 and 1928 (their verticals parallel) put the beehive's top at 1.68 to 1.70 times the
    height of the main cornice's soffit over the sidewalk, and the McCormick Building's top (260 ft, the Commission) level
    with that soffit; the pyramid (12 m) and the beehive (6.2 m) come out as their cited 40 and 20 ft. With the soffit at
    78.2 m and the cornice's top at 80.5 m (264 ft, the zoning's limit of 1923 for the main building) the beehive's top
    stands at 132.7 m (435 ft); the Commission gives the tower 430 ft. The 475 ft of Stone (1925; "Rising to a height of 475
    feet, or 215 feet above the Chicago building height limit of 264") and of the references since (Wikipedia, the
    Skyscraper Center) would put the main cornice's soffit at about 283 ft, above the limit and above the McCormick Building
    beside it; it is not used (perhaps measured from the basements). The record keeps 475 ft as the cited figure.
  - ESTIMATED: the storeys' heights (the ground storey 5.6 m, the arcade's two storeys to 13.2 m, the fourth to 16.9 m and
    the base's cornice to 18 m, storey 5 to 21.6 m, storeys of 3.54 m: the main cornice's soffit 78.2 m, the belt course
    88.8 m, the colonnade to 96.3 m, the entablature to 99.2 m, the attic storey to 102.7 m, the set-in attic to 109.2 m,
    the pyramid 111.5 to 123.5 m, the pedestal to 125.3 m, the drum to 126.5 m, the beehive to 132.7 m), from the
    photographs as above; the tower's plan (23.2 by 19 m: eight of the front's sixteen bays, its depth from the
    orthophotographs and the light court's east wall); the set-in attic's plan (14.6 by 18.2 m) and the pyramid's (12.6 by
    15.1 m at its base, 4.4 m square at its top), from the photographs and the orthophotographs; the bays (four of 2.55 m in
    each wing, eight of 2.45 m in the tower's face, seventeen of 2.95 m on Jackson Boulevard; seven and eight bays in the
    base); the windows' sizes; the light court's size (17.4 by 15 m) and its floor at the base's cornice; the beehive's
    profile (from the photographs of 1924 and 1928) and the bison's form; the urns' and the flagpoles' size.
  - ASSUMED: the base as the remodelling of the 1940s left it, the round-arched windows of the banking floors and the arched
    main entrance replaced by square-headed openings (the Commission dates the remodelling of the ground level to the 1940s;
    Wikipedia says the arches were replaced, without a date; the form of the openings in 1950 not found); the shops' fronts,
    their awnings and their blank sign bands (their names in 1950 unknown); the second entrance on Jackson Boulevard kept
    from the plan of 1924; the alley's wall, the court's walls and the wall over the Karpen Building in buff common brick;
    the floodlighting and the beacons in use in 1950 (the rule above) and the floodlights' colour (white; "colored light" in
    1924, its colour not found); the floodlights' places on the ledge round the pyramid's base; the beehive's glass glowing
    warm white; the flagpoles kept in 1950; the soot's darkening of the stone.
- **Position.** The record stood about 3.6 m west and 8.4 m south of the building's outline; it now stands on
  OpenStreetMap's outline (41.8779652, -87.6248970), the street grid turned 1.22 degrees. The record's ground tier is 47.6 m
  north and south, a little inside the outline's 48.3 m, so that the scene keeps the Karpen Building against the south wall.
  Not moved off the tracks by `tools/build_skyline.py` (the 'L' is 70 m away).
- **The scene.** No building of today's scene stands on the landmark's new ground, so none needs taking out. One comes back
  when the main line's scene is built again: the Karpen Building, 316-318 S. Michigan Avenue (way 145493037, seven storeys,
  1885 and 1899), left out until now because the old record's ground overlapped it.

## The Wrigley Building and the Jewelers (Pure Oil) Building (0.2.49)

Two landmarks by the river, a block and three blocks north-east of the 'L''s turn from Wabash Avenue into Lake Street, are
modelled as they stood in June 1950 by `src/river_towers.cpp` (`river_towers_model`; the kinds `wrigley` and `jewelers` in
`tools/build_skyline.py`). The Wrigley Building had no record; it now has one at the end of `data/skyline.json`. The Pure Oil
Building's record moves onto its OpenStreetMap outline and carries a `"model"` block; its tiers follow the model. Triangles close
to and far off: the Wrigley Building 47,550 and 2,950; the Jewelers Building 47,000 and 2,408. Far off (beyond the near skyline's
4.5 km) each is its masses, its walls with a pane of glass to every three storeys of a bay or a window column (lit or dark after dusk
as a block of rooms), its cornices, and its top (the Wrigley's tower stage by stage, the Jewelers' tower, belvedere and dome, its
temples as boxes and domes), lit after dark as close to.

- **The Wrigley Building** (Graham, Anderson, Probst & White, Charles G. Beersman designing; the south building opened 1 April
  1921, the north annex May 1924), 400-410 N. Michigan Avenue at the north-west corner of the river. Sources: the Commission on
  Chicago Landmarks' report (2 February 2012; on chicagolandmarkreports.org, wrigley-building-l318), with the tower's elevation
  drawing and photographs of about 1921-25, 1975 and 2011; the National Register's Michigan-Wacker Historic District (1978,
  no. 3); Wikipedia; a blog post of 4 August 2024 (elibaum.com) quoting the Chicago Tribune of 30 and 31 August 1931 on the
  14th-floor bridge; Wikimedia Commons: the photograph from the tower in 1950 (1950+A003005, the reflectors on
  the annex's roof), Curt Teich's postcard "Wrigley Building at Night" of the 1920s (NBY 416590) and a postcard of the 1950s or
  1960s by night, photographs of 2008 to 2023 (among them "Wrigley Building and Annex" and the drone's "Wrigley Building
  Aerial"); OpenStreetMap: relation 17460539 (outer ways 1271821350, the south building, and 68831071, the annex), the tower's
  part (way 686197567), the walkways (ways 1271821351 and 1271821349).
  - "The paper reported that the $3 million structure would face 135 feet on the north bridge plaza, 75 feet on the river, 88 feet
    on Rush Street, and 155 feet on North Water Street ... On top of the sixteen stories will rise a 188 foot tower forty-two foot
    square .... The crowning feature of the tower is to be a searchlight lantern nine feet in diameter" (the report, quoting the
    Tribune of 4 April 1920). OpenStreetMap's outline has those sides at 41.0, 23.1, 27.2 and 47.2 m and the "prow" of five feet
    at the north-east point (1.2 m). "The main body of the building rises to 210 feet, which, together with the 188-foot tower,
    brought the building to within two feet of the city's 400-foot height limit ... sheathed in enameled terra cotta rendered in six
    subtly different colors, from grayish-white near the base to a pale cream color at the top" (elsewhere in the same report: "from
    a muted light gray to bright blue white"). "The lower three floors form the base ... a tall vaulted entranceway framed by twisted
    engaged columns. Continuous piers and mullions ... A parapet with finials tops the main block, and a setback section between the
    seventeenth and nineteenth floors provides a transition between the main block and the tower. Vertical banks of windows rise to
    the twenty-third floor, above which is a clock face on each side of the tower ... Crowning the tower are a ring colonnade and
    cupola from which rises a thirty-two-foot silvered spike." The clock faces are 19 ft 7 in across (Wikipedia). The annex "also
    consists of a sixteen-story main block topped by a tower ... the east façade of the annex was set back to line up with the
    south building ... The two structures are joined by a plaza over North Water Street (constructed in 1956), an enclosed
    third-floor walkway facing the bridge plaza, and a second enclosed walkway" (the report; the second at the 14th floor, built in
    1931: the Tribune, not the 16th as the report has it).
  - *Modelled*: the south building on its trapezoidal outline, its front to the bridge plaza (four bays either side of the tower),
    the river front (six bays, two storeys below the plaza's level where the ground falls to the river), Rush Street (seven bays,
    a storey below), the face over North Water Street (twelve bays) and the prow; the base of three storeys (the shops' windows and
    transoms, the mezzanine's windows, the carved band, the third storey, the base's cornice), thirteen storeys of single windows
    between continuous piers with a panel in each spandrel, the string course under the 15th floor, the frieze and the main cornice
    on modillions, the parapet: a balustrade between pedestals, an urn on every pedestal. The tower on the front's middle: its
    corner piers with sunk panels and three windows to a storey from the ground up, the vaulted entrance at its foot (twisted
    columns, bronze doors, the clock in its glass); over the main roof the setback section (a pavilion either side, two storeys of
    windows, a broken pediment and a finial on each face), the shaft to the clock stage, the four dials with marks and hands, the
    cornice and balustrade with corner pinnacles, the arched stage (three round-headed windows a face between pilasters, a pinnacle
    on each corner), the attic (a pedimented window a face, volutes and urns at the corners), the octagonal podium with eight
    urns, the ring colonnade of twelve columns round the lantern's glass, its entablature crowned with urns, the stepped cap, the
    glazed cupola and its dome, the silvered spike to 131.0 m. The annex on its outline: its front on Michigan Avenue (five bays),
    Hubbard Street (thirteen), Rush Street (seven, a storey below), the face over North Water Street (twelve), paired windows in
    every bay, the same base, cornice and parapet; its pavilion over the front's middle (two storeys of windows, a cornice, a
    crested gable front and back with urns, a pitched roof and a pinnacle to 86.4 m). The walkways: at the third floor in the
    front's line, an enclosed storey of six windows on an arcade of three round arches over the way into North Water Street's well,
    its balustrade; at the 14th floor a closed bridge with six windows a side, on OpenStreetMap's corners. Three banks of reflectors
    on stands on the annex's roof (the photograph of 1950).
  - *After dark*: "From its inception, a key component of the design of the Wrigley Building was the lighting system ... with the
    strongest light concentrated at the tower. Except for the duration of World War II, a period during the winter of 1971 ... and
    for nine months in 1973 and 1974 during the energy crisis, the Wrigley Building has been one of the brightest night sight in
    Chicago since 1921" (the report; also "a revolving beacon at the top of the main tower and numerous powerful reflectors").
    Drawn: every face floodlit (a surface a lamp lights, once it is properly dark, as the skyline's floodlit tops) but the two
    over North Water Street, which the night photographs show dark; the offices' windows one by one (about a quarter), the shops
    and the entrance from dusk, the clock faces lit from behind, the cupola's lantern and the colonnade's glass lit (the beacon).
    The renderer's lamplight is warm, so the white terra cotta shows a warm white.
  - ESTIMATED: the storeys' heights (the ground storey 5.9 m, the second 4.3, the third 4.0, thirteen of 3.83 m to the main
    cornice at 64.0 m: the sourced 210 ft); the bays on each face and the windows' sizes (photographs); the tower's stages from the
    elevation drawing, scaled by the clock faces (the setback section to 74.0 m and its pavilions 3.7 m out from the tower, the
    clock stage 89.6 to 96.4 m, the arched stage 99.4 to 104.6, the attic to 109.8, the colonnade 111.9 to 116.5 and 5.6 m across,
    the cupola to 121.3 m, which is the sourced 398 ft over the plaza; the spike's 32 ft sourced); the six shades' values (graded
    smoothly in the model); the annex pavilion's size (10.4 by 7 m) and height (OpenStreetMap's 89.6 m for the annex from the
    lower level); the walkways' forms (photographs of 1975 to 2011); the reflectors' banks.
  - ASSUMED: the floodlighting's extent in 1950 (lit nightly then by the report; which faces, from photographs of other years);
    the beacon lit in 1950; the hands at ten past ten; the shop fronts' detail; the lower storeys' windows on the river and Rush
    Street; no light court in the annex (none seen); the domed tank house on the annex's roof that modern photographs show is left
    out (its date unknown); North Water Street open between the buildings (the plaza over it is of 1956; the scene's ground there
    is today's plaza level until the scene is built again).
- **The Jewelers Building** (Giaver & Dinkelberg, Frederick P. Dinkelberg designing; Thielbar & Fugard supervising; 1925-27; the
  Pure Oil Building from 1928 to 1962), 35 E. Wacker Drive at the south-west corner of Wabash Avenue, 61 m north of the 'L' on
  Lake Street and straight ahead of a northbound train on Wabash Avenue. Sources: the Commission's report (December 1992; on
  chicagolandmarkreports.org, 35-east-wacker-building-l195) with the architects' South Water Street elevation of 22 May 1925, the
  second floor plan of 1925 and a photograph of 1927; the National Register's Michigan-Wacker Historic District (1978, no. 9);
  Wikipedia; Chicagology (the Chicago Tribune of 16 April 1924, 4 July 1926 on the "ornamental tank screens", the colour
  photograph of 3 November 1929; photographs of 1926 to 1929; the Elgin clock); C. W. Cushman's colour photograph of North State
  Street, 1 October 1944 (Indiana University, P02887); a night photograph of the river of about 1935 (Alamy CPHTY5); Curt Teich's
  postcard "Wacker Drive at Night" of about 1930 (NBY 415585); OpenStreetMap's outline (way 124865488).
  - "The main body ... stands 23 stories tall and is crowned by a 18 story tower ... The first floor is clad in gray limestone,
    however nearly the entire exterior above this level is faced with tan-colored terra cotta ... The first four floors form a base
    ... three Renaissance-inspired arches over the main entrance. The fifth floor ... provides a cornice ... floors six through
    eighteen ... seven pairs of windows between massive corner elements that are punctuated with one window ... arches rather than
    lintels above the windows on the eighteenth floor ... The nineteenth floor is defined by classical string course moldings above
    and below ... coats-of-arms between the windows on the 21st floor. The windows of the 23rd floor are incorporated into the
    crowning element, separated from one another by brackets that support the cornice and the balusters above. The open towers on
    the four corners of the main block were used to disguise the water towers ... The 25th floor ... faced with bands of rustication
    ... crowned by a dentil cornice and baluster which border a promenade that opens from the 26th floor ... The corner elements of
    the tower are hexagonal in plan and faced with banded rustication ... The cornice that crowns the 35th floor separates the
    square plan of the shaft of the tower from the circular plan of those floors above ... the 40th, with its 30 foot ceilings and
    panoramic views of the city through monumental scale arches, was the 'belvedere' level ... The oculus in the center of top of
    the dome served as the vent" and "dark green punctuation of the spandrels between the 20th, 21st, and 22nd floors" (the
    report); the clock "mounted on the third floor at the Wabash Avenue and Wacker Drive corner ... donated ... by the Elgin
    National Watch Company". Heights from the elevation of 1925 scaled to its 523 ft: the main block's 24th floor 80.9 m (the
    drawing's 265 ft), the 26th 89.3, the 36th 123.3, the belvedere's arches 133 to 144 m, the dome's springing 147.6 m.
  - *Modelled*: the main block on its outline (50.75 by 43.96 m): on each face the corner elements with their single windows and
    banded quoins and the bays of paired windows between rusticated piers (seven on Wacker Drive and Haddock Place, six on Wabash
    Avenue and Holden Court); the ground storey of limestone (shop windows; on Wacker Drive the entrance's doors in the middle three
    bays), the base's framed openings (on the entrance's bays three arched windows two storeys high and a coat of arms in each
    spandrel), the fifth floor's frieze of tondi and its cornice, the shaft with the 18th floor's round-headed windows, the 19th
    between string courses, the green spandrels, the coats of arms on the 21st floor's piers, the 23rd's brackets, the cornice on
    its dentils and the balustrade; the four corner temples (base, rusticated corner piers and columns round the tank, entablature,
    attic with oval lights and urns, dome and finial); the tower's rusticated base with its small windows, dentil cornice and the
    promenade's balustrade with urns; the shaft with chamfered corner piers in banded rustication and three pairs of windows a face,
    the 35th's round-headed; the band of round windows, the great cornice on corbels, the attic with relief panels, the balustrade;
    the belvedere's drum with twelve arched windows between pairs of columns, its entablature and attic with urns, the four corner
    piers round it with sunk panels and urns; the ribbed dome with eight dormers and the oculus' ring; the Elgin clock on the
    corner (a box with a dial to each street, TIME under each, a canopy, a lantern of glass beneath).
  - *After dark*: the tower floodlit from the 26th floor's promenade up, its belvedere and dome included (lit when new: "BEJEWELED
    TOWERS, GOLD AND SILVER, light Chicago's marvelous skyline ... the lighted peaks of the Carbide and Carbon building; of 333
    North Michigan Avenue; the Pure Oil building ...", the Tribune of 3 November 1929; the photograph of about 1935 and the
    postcard of about 1930 show the tower and the belvedere lit and the main block dark); its base and the temples dark (the 1935
    photograph); the belvedere's arched windows lit (the Stratosphere Club opened in the tower in 1937); the offices' windows (about a
    fifth), the shops and the lobby; the Elgin clock's dials; the PURE OIL sign. By the rule the skyline's towers follow in
    `tools/build_skyline.py` (floodlit if the research says it was at some point): the floodlighting in 1950 not verified
    (`FLOODLIT` in `src/river_towers.cpp` turns it off).
  - *The sign*: the old record's note ("About 1950 a large PURE OIL sign") is all that was found; no photograph or text of it.
    Drawn [ASSUMED: its form, size and place]: PURE OIL in letters 4 m high on a steel frame on the main block's roof behind the
    Wacker Drive balustrade, facing the river, lit with bulbs after dark; from behind, the letters' plain backs. `SIGN` turns it off.
  - ESTIMATED: the tower's plan (its base 28.7 m square, the shaft 21.9 m, the drum 17 m and the dome 14.6 m across) and its
    stages' heights, from the elevation; the temples' size and place (6.1 m square, centred 3.9 m in from both faces); the corner
    piers of the belvedere (3.5 m square); the bays on Wabash Avenue and Holden Court (six, against the sourced seven on the main
    front); the windows' sizes; the ground storey's openings; the Elgin clock's size; the tan's and the dome's shades under the soot
    of 1950 (Cushman's photograph of 1944). ASSUMED: the floodlighting and the belvedere's windows lit in 1950; the sign; the shop
    fronts' detail; the alley faces (Haddock Place, Holden Court) as the street faces without shops (the 1944 photograph shows a
    fire escape on the Holden Court face, not drawn).
- **Positions.** The Wrigley Building's record stands at the middle of its two outlines on OpenStreetMap (41.8896610,
  -87.6247811), the street grid turned 1.75 degrees; the Pure Oil Building's moves 19 m west and 4 m south onto the middle of its
  outline (41.8865278, -87.6267919), the grid turned 0.33 degrees. Neither is moved off the tracks by `tools/build_skyline.py`
  (the 'L' 61 m south of the Jewelers Building, 408 m from the Wrigley Building).
- **The scene.** Today's map has no outline of the Wrigley Building in the scene's extracts (it is a multipolygon, relation
  17460539), so the scene filled its site with stand-ins from the 1938 air photograph: when the scene is built again the new
  record's ground takes out stand-ins -10677 (seven storeys, over North Water Street and both buildings), -11004 (seven, over the
  annex's west part) and -10678 (four, mostly over Hubbard Street). The Pure Oil Building's ground, moved onto its outline, now
  also takes out stand-in -10570 (eight storeys, which reached 14 m into the building's outline from Holden Court); way
  124865488 (35 East Wacker), way 1177936142 and stand-in -10652 stay out. No way of today's map is newly taken out.

## The Tribune Tower and the Palmolive Building, with the Lindbergh Beacon (0.2.49)

Two towers of North Michigan Avenue, until now stacks of boxes, are modelled as they stood in June 1950 by
`src/michigan_towers.cpp` (`michigan_towers_model`; the kinds `tribune` and `palmolive` in `tools/build_skyline.py`), and
after dark the Palmolive Building's beacon sweeps the sky. Their records in `data/skyline.json` now stand on OpenStreetMap's
outlines and carry a `"model"` block; their tiers follow the models (what their ground clears, where their name boards
stand). Triangles close to and far off: the Tribune Tower 26,854 and 2,877; the Palmolive Building 25,708 and 2,696; the
beacon's turning lamp 174, its sweeping beam 144, its fixed beam 128, each lamp's glare 96. Far off (beyond the near
skyline's 4.5 km) each is its masses, its window strips (a pane of glass to every three storeys, lit or dark after dusk as a
block of rooms) and its lit top; no pinnacles, tracery or ornament.

- **The Tribune Tower** (John Mead Howells and Raymond M. Hood, the winning design of the Tribune's competition of 1922;
  built 1923-25), 435 N. Michigan Avenue, north of the river at Hubbard Street. Sources: the Commission on Chicago
  Historical and Architectural Landmarks' preliminary staff summary (June 1986; archive.org, CityOfChicagoLandmarkDesignation
  Reports, TribuneTower), with Bob Thall's photographs and the first floor plan; the Tribune Company's booklet Glimpses of
  Tribune Tower (1943; archive.org, glimpsesoftribun00trib); the Chicago Tribune of 7 July 1925, 16 December 1928, 3
  November 1929 and 25 December 1938, the Picture Encyclopedia of 1928 and St. John Ervine (February 1929), as quoted by
  Chicagology (skyscrapers057); photographs of 1950 and 1952 (the Archie family's slides on Wikimedia Commons:
  1950+A003005, 1950+A003013, 1952-CM02019), of 11 August 1956 from the Prudential Building ("Downtown Chicago at night"),
  of 2007 and 2009 (Commons), and the linen postcard "The Tribune Tower, By Night, Chicago" (Curt Teich 2A-H470, about 1932;
  the Newberry Library, NBY 416688); Wikipedia's WGN-TV; OpenStreetMap's outline of the Tribune's block (way 150407241).
  - "The Tribune Tower rises thirty-six stories above Michigan Avenue. At its base, it extends 100 feet along Michigan
    Avenue and 136 feet [east] of the avenue where it adjoins the 1920 printing plant. The tower effect is created by a
    series of setbacks, the first of which occurs above the third floor. At the twenty-first floor, the [easternmost]
    portion of the building ends and the tower becomes square in plan. Above the twenty-fourth floor, the main shaft of the
    building is topped by an octagonal tower which is stepped back slightly at the thirty-third and thirty-fourth floors. On
    each side of the building, two prominent piers continue above the twenty-fourth floor in the form of flying buttresses,
    a distinctive feature derived from the south tower of Rouen Cathedral." "At the base is a monumental three-story arched
    entranceway containing a richly detailed stone screen above the two doors. Gothic screens frame the windows of the
    fourth floor where the first setback occurs." (the staff summary, whose "westernmost" is the rear's east end: the
    photographs show the rear part ending at the 21st floor). "It rises 36 stories, 456 feet above the level of Michigan
    Avenue"; "the delicate spindle which is the flag staff"; "The promenade on the Tower's 25th floor suggests an ancient
    Gothic cloister" (Glimpses, 1943). The flagpole 110 ft tall (Tribune, 1925); "seven-story flying buttresses" (1938).
  - *Modelled*: the base of three storeys over the lot, its carved front 0.4 m proud of the shaft: on Michigan Avenue the
    portal, a pointed arch three storeys high with its archivolt, the stone screen of mullions and transoms over the two
    bronze-framed doors and the lobby's light behind them (lit from dusk), buttressed jambs with pinnacles, three bays of
    windows either side; eleven bays on the north and south fronts; tall ground-storey windows, the second floor's square
    under hood moulds, the third's pointed; the cornice and, on the setback, a gable on slender posts over each window of the
    fourth floor with a pinnacle between (the Gothic screens). The shaft of limestone over the lot to the 21st floor and the
    square tower on to the 24th: continuous piers standing out (the corner piers and the two piers near each corner that
    rise into the crown's buttress piers broader), the windows in recessed strips between them, dark spandrel panels with sunk
    tracery, the 24th floor's windows round-headed; the rear part's roof at the 21st floor with a parapet, a cresting, tall
    pinnacles at its corners and a gable on its east face. The crown: the screen round the promenade (a carved base, tall
    open lancets between mullions, a band and a cresting of pinnacles, clusters of pinnacles at the corners); eight buttress
    piers, two to a face near each corner, their tops ringed with blind lancets under a cap and pinnacles; from each a
    flying buttress to the octagon, a bridge of stone over a pointed arch; the octagon, its sides to the streets broader
    than its cut sides, with a bay of two lights up each street side and one light up each cut side, tall shafts at its
    corners rising into pinnacles, its gallery of openwork; the upper stage set in, a tall arched window to each side, its
    gallery and pinnacles; the lantern, an arch open on each side, its cornice, its low roof and its crest of pinnacles; the
    flagstaff, 110 ft, white with a gilt ball.
  - *No television mast in 1950*: WGN-TV transmitted from a tower on the Daily News Building from 1948 and moved to the
    Prudential Building on 15 January 1956 (Wikipedia, WGN-TV); the tall thin mast over the crown in the photographs of 1952
    and 1956 has the flagstaff's height (about the crown's own, 110 ft) and is drawn as the flagstaff.
  - *After dark*: the crown lit amber, as the Tribune announced on 16 December 1928 ("soft, but intense, amber light",
    concealed lamps throwing "soft gleams along the lines"; "the amber crown", 3 November 1929), and as the postcard of about
    1932 shows it: the screen, the piers, the flyers, the octagon and its stages, as surfaces their lamps light (gfx.h), on
    with the skyline's floodlit tops once it is properly dark. By the rule the skyline's towers follow (floodlit if the
    research says it ever was), the lighting is ASSUMED in use in 1950: the photograph of 1956 shows the crown dim, if lit at
    all. `AMBER` in `src/michigan_towers.cpp` turns it off. The offices' windows light one by one (about a third of them: the
    newspaper worked through the night).
  - ESTIMATED: every height but the crown's top: the ground storey 7.0 m, the 2nd and 3rd 3.8 m, office storeys of 4.0 m (the
    rear part's roof 86.6 m, the shaft's 98.6 m), the screen's top 108.0 m, the octagon's galleries 125.5 and 133.5 m, the
    lantern's cornice 137.0 m, the piers' tops 120.5 m, the flyers' tops 117.8-118.6 m and their arches' apexes 115.0 m (scaled
    from the photograph of 1952, which with these storeys puts the crown's top at the documented 456 ft); the octagon's size
    (14.8 m across its flats, its street sides 8.2 m, its cut sides 4.7 m) and the stages' set-ins; the piers' size and
    places (2.7 m square, 1.5 to 4.2 m from each corner); the portal's size (7.6 m wide, 13.3 m to its apex); the base's
    projection (OpenStreetMap's 31.3 m against 100 ft); the window counts (ten strips to a face of the square tower, three on
    the rear part's sides; eleven bays on the base's north and south fronts) and the windows' sizes; the stone's shades (a
    warm buff for the crown, after the colour photograph of 1952). ASSUMED: the crown's lighting in use in 1950 (above); its
    colour, one amber for all the lit parts (the postcard shows the octagon's top redder); the flagstaff's paint and gilt
    ball, and no flag after dark; the base's north and south fronts' windows and the east wall plain against the plant;
    the rear part's top (from the photograph of 2007).
- **The Palmolive Building** (Holabird & Root, 1927-29), 919 N. Michigan Avenue at the south-east corner of Walton Place.
  Sources: the National Register of Historic Places registration form (Susan Baldwin and Lara Ramsey, 2003; listed 21 August
  2003; archive.org, NationalRegisterNominationsForChicago, PalmoliveBldg.NrNom), quoting Henry J. B. Hoskins in
  Architectural Forum, May 1930; the Commission on Chicago Landmarks' designation report (submitted 7 April 1999;
  archive.org, CityOfChicagoLandmarkDesignationReports, PalmoliveBuilding), with the rental brochure's ground and typical
  floor plans of 1929 and photographs of about 1930 (the building and its beam at night from the lake; the beacon hoisted;
  the mast's top); the Chicago Tribune of 28 August 1930, 1 March 1942 and 1968 and Modern Mechanics of July 1930, as quoted
  by Chicagology (skyscrapers037); the photograph of 11 August 1956 from the Prudential Building; the postcard "The Historic
  Water Works and Palmolive Building at Night" (the Newberry Library, NBY 415017); photographs on Commons ("Palmolive
  Building", 2007; "Lindbergh Beacon", the restored beacon); OpenStreetMap's outline (way 143756601, 69.5 x 31.5 m).
  - "The building plan is basically rectangular at street level ... to the property lines on all sides at the first floor
    level." "Above the rectangle of the two-story base ... the plan pulls in to form the shape of the capital letter I, with
    the short bars facing west and east. Rising through the center of the plan is the core thirty-seven story tower, flanked
    by symmetrical wings ... that telescope with setbacks at the 3rd, 11th, 18th, 22nd, 34th and 37th stories. At the core,
    the central five bays of the north and south elevations above the second story recess a depth of one bay and rise
    nearly unbroken to the thirty-seventh story ... The core of the building is seven bays wide east to west, by three bays
    in width from north to south. The wings extend the facades to eleven bays by five bays at the third floor. In addition,
    the first two stories have extra, recessed bays on both the east and south that drop off except for the three central
    bays of the east elevation, which rise to the 17th story." "Each bay of the facade, all the way around the building,
    projects or recedes from the one next to it. The projecting tiers are framed by continuous piers of limestone, and
    divided by smooth limestone spandrels, while each of the receding bays is narrowly framed and has a dark ornamented terra
    cotta spandrel." The wings' end bays narrower with single windows from the 11th floor; three bays at the ends from the
    18th; at the 35th "the projecting bays are pulled in to a lesser depth, and the east and west are pulled in forming
    another setback"; the 37th floor "a true penthouse ... chamfered at all four corners, and a simple cornice extends around
    the top below a parapet"; "Above the 37th story is a limestone faced mechanical penthouse that also serves as a base for
    the beacon"; the mast "a steel framework sheathed with tapering units of brushed aluminum"; carved limestone spandrels of
    scarabs and papyrus in the receding bays at the 8th and 10th floors; the storefronts "two-story units ... separated by
    cast iron fluted attached columns with illuminated terminations that extend above the second story", surrounds of cast
    iron with nickel trim, five bays on the west and eleven on the north, the main entrance in the third bay from the east
    on Walton Place and another in the middle bay on Michigan Avenue (the nomination). "Rising 468 feet above North Michigan
    Avenue" (the nomination); the parcel bought in 1927 "231' x 172'" (the report): the building itself is about 105 ft deep
    on the brochure's ground floor plan and OpenStreetMap's outline, so the nomination's "172 feet facing on North Michigan
    Avenue" is the parcel's, not the building's.
  - *Modelled*: the shops' two storeys to the lot lines: on Walton Place and Michigan Avenue the cast-iron columns and the
    lamps on them, the display windows, nickel-trimmed transoms, the second storey's windows, fluted spandrels, the two
    entrances; the south and east walls plain against the neighbours. Over them the I: the wings and the core's middle five
    bays set back a bay, the east bay's middle three bays to the 17th floor; the wings set in at the 11th floor with narrower
    end bays and single windows, two and a half bays deep and three wide from the 18th; the core alone from the 22nd, seven
    bays by three, its middle five set back further; the ends drawn in at the 35th; every face of bays standing out and set
    back by turns, the ones standing out wider, framed by limestone piers with a pair of windows parted by a mullion and
    smooth spandrels, the set-back ones narrower dark channels of terra cotta spandrels patterned with papyrus; the scarab
    panels; parapets and copings on every setback; the 37th floor's penthouse with its corners cut off, its cornice and
    parapet; the machinery penthouse, louvred; the mast, octagonal, fluted, tapering, four fins at its foot; its two
    galleries, the lower open, the beacon's platform railed, the beacon's pedestal; the fixed searchlight on the lower
    gallery, aimed at Municipal Airport; the floodlights (projectors) on the roof decks.
  - *After dark*: the offices light one by one (about a fifth to a quarter of them), the shops and the lobby from dusk, the
    columns' lamps. Floodlit as built: "An elaborate system of floodlighting has been provided covering practically the
    entire exterior of the building and utilizing a total of 372 projectors which have a current consumption of
    approximately 175 kW. These projectors are distributed in general on all roof decks on all sides of the building"
    (Hoskins, 1930); "floodlights at the bases of the setbacks emphasize the structure's verticality" (the report); the
    floodlights were put out on 1 March 1942 for the war (Tribune), and the photograph of 1956 shows the building floodlit.
    Drawn: three storeys of the walls over each roof deck (the shops' roof before the core's middle and on the south and east,
    the wings' setbacks at the 11th and 18th floors), the core above the 22nd floor whole, the 35th and 36th floors, the
    37th floor's penthouse, the machinery penthouse and the mast, as surfaces their lamps light, on with the skyline's floodlit
    tops; the window glass in them dark or lit by its own rooms.
  - ESTIMATED: the bays (scaled from the brochure's typical floor plan: the wings' 5.92 m east and west, the core's middle
    bays 5.39 m, 5.53 m north and south) and the extra bays (6.9 m on the east, 3.9 m on the south); the storeys (the shops
    9.0 m, offices 3.62 m: the setbacks at 38.0, 63.3, 77.8, 124.8 and 132.1 m; the 37th floor's roof 137.1 m; the machinery
    penthouse's top 142.6 m, the nomination's 468 ft); the set-ins (the wings 1.6 m at their ends and 1.4 m at their sides at
    the 11th floor, standing 0.6 m out from the core from the 18th; the core's middle set back a further 0.9 m from the
    22nd; the ends drawn in 2.4 m at the 35th); the bays standing out 0.45 m, and 1.2 and 0.8 of their mean width; the
    windows (1.35 m wide in the bays standing out, 1.55 m in the set-back ones, 2.15 m tall); the penthouse's plan (21.0 by
    13.6 m, corners cut 2.2 m: about the nomination's 2,914 sq ft) and the machinery penthouse's (11.2 by 8.8 m); the mast's
    taper (3.3 m across its flats at its foot, 2.3 m at the top), its fins (1.7 m out, 9.5 m up) and the galleries (5.4 m
    across; the lower 3.4 m under the platform). ASSUMED: the floodlighting in use in 1950 (the skyline's rule; the
    photograph of 1956 shows it in use) and which walls it lit (above); the projectors' places on the decks; the shops'
    fronts in detail (their 1929 design, remodelled in 1967 and 1982); the south and east walls of the shops plain.
- **The Lindbergh Beacon** (the Palmolive Beacon): two billion candlepower, the gift of Elmer A. Sperry, lit by President
  Hoover's signal on 28 August 1930; "The beacon consisted of a carbon-arc light that revolved through the skyline every 30
  seconds, and a second, fixed beam that pointed toward the municipal airport to direct planes" (the nomination); "the
  revolving carbon-arc beacon ... swept across the night sky every 30 seconds. A second beam, underneath the main beacon, was
  set in a fixed position pointing to the southwest toward the Chicago Municipal (now Midway) Airport" (the report); its beam
  "pitched two degrees above the horizon" so as not to blind people on the ground (Modern Mechanics, July 1930); the main
  ray 60 inches across, "blue gray"; the fixed beam of 1.1 billion candlepower from a 36-inch light (Tribune, 28 August
  1930); the beacon's platform 602 ft above the street (the same). Put out on 1 March 1942 for the war, relit in 1944 with a
  new light (the nomination), working until 1981 (the report): so it was sweeping the sky in June 1950.
  - *Drawn* (`lindbergh_beacon` in `src/michigan_towers.cpp`, its meshes made once with the building's close model): the
    lamp itself, a grey drum on a yoke over a turntable on its pedestal, turning with its beam after dark and at rest by day,
    within 3 km; after dark the sweeping beam, one turn every 30 seconds, pitched 2 degrees up; the fixed beam toward
    Municipal Airport (bearing 220 degrees, 16.5 km off: the airport's position from Wikipedia), from the searchlight on the
    lower gallery; and each lamp's glare, a disc of light square to the eye, flashing out as the beam sweeps past it. Each
    beam is a ribbon along the beam's axis, turned about it every frame to face the eye, so that its width always shows
    whole: bright and narrow at the lamp, spreading (a degree and a quarter for the 60-inch beam), its light falling off from
    its middle to its edges and along its length (the light a beam scatters, seen from the side, the brighter the nearer
    the lamp), drawn blended, unlit and unfaded with distance (`DRAW_GLOW | DRAW_FAR`), 13 km of the sweeping beam and 9 km
    of the fixed one, so that it shows for miles (from the 'L' just north of Belmont, 5.6 km off, it crosses the
    sky). Faint in the dusk, full once the night is dark (four strengths, by how dark the night is). It burns from the
    time the skyline's floodlit tops come on until dawn, long after the floodlights go out.
  - *The hook in sim.cpp*: one call in the frame's blended pass, after the scene's opaque parts and the sorted glass, draws
    whatever `lindbergh_beacon` hands back (each part a mesh, its placement and its draw flags), so that the beams test
    against everything drawn before them and hide nothing; `BeaconPart` and `lindbergh_beacon` are declared in
    `src/skyline.h`.
  - ESTIMATED: the drum's size (1.9 m across, 2.1 m long), the beams' spread and the length drawn, their fade and strength,
    the glare's size and flash. ASSUMED: the turning's sense (clockwise seen from above); the lamp at rest by day facing
    east; the fixed beam's pitch (1 degree up); the beacon on from dusk to dawn every night; the drum's grey paint; that the
    light of 1944 swept and aimed as the one of 1930 did.
- **Positions.** The Palmolive's record stood 16.6 m west and 1.0 m north of the building's outline's centre, the Tribune's
  6.0 m west and 1.7 m north of the tower's lot; both now stand there (41.8997712, -87.6235101 and 41.8903851,
  -87.6236274), the street grid turned 1.09 and 1.5 degrees as the outlines lie. The Palmolive's tower stands 3.5 m west and
  1.9 m north of its outline's centre (the shops' extra bays on the east and south). Neither is moved off the tracks by
  `tools/build_skyline.py`.
- **The scene.** Today's buildings on the two grounds: the Palmolive Building itself (way 143756601) and, by a few
  decimetres of its outline, the Westin Michigan Avenue hotel of 1963 to its south (way 148554645); the Tribune's whole
  block (way 150407241: the tower, the printing plant of 1920 and its enlargement of 1948, the WGN building of 1935 and the
  court). All three were left out with the old records as well, so the scene needs nothing new taken out; but the plant and
  the WGN building, which stood in 1950, are missing with the Tribune's block (a model of them later).

## Nash Motors' ranges along 60th Street: their walls (0.2.49)

- The four brick ranges with monitor roofs on 60th Street, west of the tracks, stand 4 m apart, but the model had treated
  them as built against one another: the second (the one with the boiler's stack), the third and the fourth had no walls
  on those alleys, and the first none on its south side, so the buildings stood open there. Every range now has its four
  walls, with their windows (`src/edgewater_nash.cpp`).
- The south-east block's north wall, east of the two-storey range along 26th Avenue (where the assembly building no
  longer stands against it), is drawn as well.

## Church towers: their faces inside the church (0.2.50)

- A tower standing in a church's front has faces that look into the nave, and they are drawn a second time as the inside's
  walls (lit as a room after dark, seen through the windows). They were carried to a metre over the ridge and across the
  tower's whole width, so where the roof falls away from the ridge beside the tower, and where a tower stands out past the
  front or side walls (St. Vincent de Paul's pair), they showed outside as pale faces, glowing at night (St. Michael's above
  the nave's roof, St. Vincent de Paul's down its towers' sides). Now each is cut to the stretch within the body's walls and
  to under the roof, 0.35 m below its slope (`tower` in `src/church.cpp`), for every modelled church.

## Floodlit faces: lit, not glowing (0.2.50)

- A floodlit face (the floodlit tops' threshold, 150/255, on a face that is not dark) was drawn by one of the lamp rules:
  the detailed models' as a lamplit room's wall (its colour times 1.25 plus a tenth), the plain skyline tops' as a lamp (warm
  white). On white or pale stone both came to nearly white: the Wrigley Building, the Merchandise Mart's top and the other
  floodlit towers stood out as glowing cut-outs, brighter than any lit window. Now such a face shows its own colour in the
  floodlights' warm light, at about two thirds of it (times 0.66, warmed to 1.00 : 0.90 : 0.74), a little under a lit
  window, and the night's haze softens it half as much as a lamp's (the page's shader in `web/electroliner.js`, and
  `src/gfx_soft.cpp`). The brightness is a judgment, ASSUMED: the photographs of the period, long exposures, show these
  buildings blazing white.

## The Vic Theatre and the Belmont-Sheffield Trust and Savings Bank Building (0.2.50)

Two buildings at the North Side 'L''s Belmont station, until now stacks of boxes, are modelled as they stood in June 1950 by
`src/belmont.cpp` (`MODEL_VIC_THEATRE` and `MODEL_BELMONT_SHEFFIELD`; the kinds `vic_theatre` and `belmont_sheffield` in
`tools/build_skyline.py`), each drawn whole within the near skyline's 4.5 km and as its masses beyond (triangles close and
far: the Vic 15,083 and 1,022, the bank 15,709 and 1,350). Far off they are their walls with the windows as panes on them,
the cornices and bands, the Vic's towers, battlements, canopy and tank house, the bank's arch and the hotel's sign; close to,
every window in its reveal, the terra cotta and the stonework, the doors, the shops, the signs and the lamps. Both records in
`data/prominent.json` now stand at their OpenStreetMap outlines' centres with `"model"` blocks (the street grid 1.3 degrees
off the frame's axes), their ground tiers covering the outlines. The Vic's back is against the 'L' beside the Belmont
platforms; the bank stands across Sheffield Avenue to the north-west, its upper storeys over the shops at the corner from the
trains.

- **The Victoria Theatre** (1912), 3145 N. Sheffield Avenue, between Sheffield Avenue and the 'L': a vaudeville house built
  for Frank A. P. Gazzolo and Robert E. Ricksen (John Eberson or J. E. O. Pridmore the architect: the sources differ); sold
  in 1924 to Mrs. Charles E. Kohl, who renamed it the Vic; the German Theater, with operettas, from about 1927. Sources:
  Cinema Treasures, theatre 341, and its comments: the Tribune's account of the opening, 1912 ("The front is of French
  renaissance design and the back, which immediately abuts the 'L' station, is got up in imitation of an ancient German
  castle. The building is 97x127 and is about five stories high"; "The lobby is two stories high ... It has a depth of twenty
  feet"; "two box offices and the theater is connected with the 'L' station by a lighted tunnel"); its photographs: the
  Sanborn map, Volume 9 sheet 65 (VICTORIA THEATRE, 1,414 seats, fireproof, brick and steel, tile roof, the stage across the
  back, "12,000 GAL. GRAV. TANK IN IRON HO. ON ROOF", a vent 15 ft square on the roof); a drawing of the front (NEW VICTORIA
  THEATRE); 1922, Sheffield Avenue from the south (the canopy with VICTORIA standing on it); 1939 and 1957 from the Belmont
  platform (the east face and the board to the trains); about 1960 (the board's frame, THE VIC THEATRE on its frieze); 1968
  and 1978 from the 'L'; the front with the old canopy and its crest, the attic's windows not yet filled in (THSA collection,
  about the 1970s); 2003, 2005, 2012 and 2023 (the painted sign on the north face). Chicagology's page on the theatre (its
  owners of 1912, the sale of 1924, the Plasterers' Institute); chicago-l.org's Belmont station page; the 1938-39 air
  photograph for the roofs; OpenStreetMap way 210326354 for the plan (38.2 by 26.6 m).
  - *The plan:* the front block on Sheffield Avenue (three storeys, the lobby two storeys high and 20 ft deep), the
    auditorium, and the stage house across the whole width at the back, 10.6 m deep (the Sanborn map); the alley along the
    south side, a passage 2.5 m wide on the north to the shops at the corner of Belmont Avenue.
  - *The front,* cream terra cotta: a granite plinth; a rusticated ground storey with five round-headed doorways (oak doors
    with glazed panels under fanlights, voussoirs and a keystone round each head) and a poster case at either end ("the Box
    Office window was just a poster case", a comment on the THSA photograph); over it red brick between a giant order of
    pilasters, paired between the five bays, a window under a hood on consoles in each bay with a term (a head on a narrow
    shaft) over it; quoined end pavilions, each with a window and a roundel; the entablature, panels and garlands on its
    frieze, the cornice on dentils and modillions; the attic in red brick with its row of small windows (filled in since), a
    cream band and the coping.
  - *The canopy* of 1912 (the drawing; still there in the 1970s with its crest): a flat roof 3 m out on four tie rods from
    the front, a crest of scrolled lozenges along its face, globe lamps on posts, bulbs round its edge and in rows under its
    coffered soffit. Standing on it, where VICTORIA stood in 1922, THE VIC in bulbs on a dark red panel over a board with the
    programme (TWO FEATURES, MATINEE DAILY).
  - *The sides:* the front's terra cotta turning the corners; common brick with piers along the auditorium, two exits under
    iron hoods and the balcony's exit to a fire escape on each side, the front block's windows in two rows; the stage house's
    sides, the loading door on the alley; on the north face, over the shops at the corner, the old painted sign (PHOTO PLAYS,
    ORGAN), faded.
  - *The back,* "got up in imitation of an ancient German castle": the stage house's east face between square corner towers
    that rise past its battlements (arrow slits, a corbelled course, merlons at their corners); a string course on a corbel
    table, the parapet and merlons; on the face the board to the trains in a stone frame, THE VIC THEATRE in raised letters
    on its frieze (as about 1960), with the theatre's words of 1939 (PERFECT SOUND, COMFORTABLE SEATS, TWO FEATURES ON EVERY
    PROGRAM, MATINEE DAILY) and three lamps on goosenecks under it; a corbelled false oriel either side of the frame,
    octagonal, with rings and a spirelet; piers on the blank half, a small recessed panel (1957).
  - *The roofs:* the front block's of tar; the auditorium's light grey (the air photograph), with two ventilators; the stage
    house's inside the battlements, its smoke vent, a vent stack and the boiler's stack; the gravity tank's iron house with a
    pyramid roof at the stage's south-east corner (the Sanborn map).
  - *After dark* the canopy's bulbs and globes, THE VIC and the board light at dusk, the lobby glows through the doors' glass
    and fanlights and the poster cases light; the board to the 'L' lights under its lamps; the offices' windows light one by
    one.
  - ESTIMATED: the heights, the front's from its photographs scaled by its width (the ground storey's cornice 6.15 m, the
    capitals 13.5 m, the main cornice 14.85 m, the attic's coping 16.6 m; the auditorium's walls the same; the stage house's
    string course 20.4 m, its merlons 22.3 m, the towers 23.2 m and their merlons 24.05 m; the tank house 24.5 m, its roof's
    point 25.3 m); the front's rhythm (the pavilions 2.6 m, the bays 4.35 m and the doorways 4.9 m apart, the doorways 2.2 m
    wide); the canopy (20.8 m long, 3 m out, its soffit 4.65 m and its top 5.2 m; the board 5.2 m wide to 6.45 m, the name's
    panel 4 m wide to 7.55 m); the board to the 'L' (8 by 4.2 m, its frame 10.1 to 16.3 m) and the oriels (9.2 to 19.1 m);
    the openings in the side walls; the tank house's size. ASSUMED: the canopy, its crest and lamps still there in 1950, with
    THE VIC and the board on it (VICTORIA in 1922; no photograph of the front between 1922 and the 1970s was found) and their
    words; no vertical sign (the drawing shows one, no photograph does); the board to the 'L' with its words of 1939 ("SPRING
    CUSHION" left out; a car dealer's board by 1957); the painted sign on the north face; the tank house still on the roof;
    the roofs' ventilators, vent stack and boiler's stack. The tunnel to the station is not modelled.
  - Not settled: whether the Vic showed films in June 1950. A Cinema Treasures commenter has it reopened for Essaness as the
    Vic from 1934 to 1952; Chicagology has it closed in 1932 and the Plasterers' Institute its tenant into the late 1940s
    (another account dates the Institute from 1945); the board to the 'L' advertised the theatre in 1939. The model shows it
    open, lit after dark.
- **The Belmont-Sheffield Trust and Savings Bank Building** (1928, John A. Nyden), 1001 W. Belmont Avenue at the south-west
  corner of Sheffield Avenue, 104 m west of the track. Sources: the National Register nomination of 1983 (archive.org,
  NationalRegisterNominationsForChicago): 125 ft on Belmont and 100 ft on Sheffield, six storeys, concrete, limestone on the
  first four storeys and buff brick on the top two, a shallow cornice over the third, Medusa medallions on the fourth
  storey's piers "separating the five window bays on Sheffield and end bays on Belmont", geometric mouldings and a deeper
  cornice over the fourth, limestone spandrels on the top two, "a brick parapet capped by acanthus ornament"; the Belmont
  front symmetrical in five bays projecting toward the middle, which projects upward as well; the arched entrance,
  "reminiscent of the Renaissance work of Alberti", three storeys high on strong Ionic columns, the doorway within painted
  blue-green and a bronze lantern hanging in the shallow vault; the hotel's and offices' entrance on Sheffield "also
  ornamented with Classical detailing"; U-shaped above the second storey round a light court of about 1,500 sq ft in the
  centre rear, the banking room's skylight. Wikipedia (the bank open from 1929 until 1932-33; the Montfield Hotel in the
  upper floors; the rationing board in the war; the Lake View Citizens' Council in the 1950s); Wikimedia Commons photographs
  of the 2010s (the fronts, the arch and its carved name); Cinema Treasures' photograph of 2005 from the 'L'; the 1938-39 air
  photograph; OpenStreetMap way 210326384 for the plan (37.9 by 29.8 m).
  - *The plan:* Belmont Avenue on the north, Sheffield Avenue on the east, the alley on the west (its wall stepping in 2 m
    along its south part, as the outline has it), the lot to the south. Two storeys over the whole lot; above them a U round
    the light court, its floor the banking room's roof with a glazed hip skylight.
  - *The Belmont front:* five bays stepping forward toward the middle (the side bays 0.15 m, the pavilion 0.40 m): in the end
    and side bays a triple window to each storey over a shop; in the pavilion the arch, and over it a triple window between
    single windows; the two cornices, the medallions on the end bays' piers, the spandrels, a frieze of panels, the parapet
    and its acanthus, the pavilion's parapet raised over it with a panel. The windows' places were measured off a photograph
    of 2017.
  - *The arch:* round-headed, on Ionic columns on pedestals with an impost over each capital; the archivolt's mouldings, a
    scrolled keystone, a medallion in each spandrel; within, the shallow barrel vault, the blue-green screen with its doors,
    the carved panel BELMONT-SHEFFIELD TRUST AND SAVINGS BANK over them (as it is today), the glazing up into the head, the
    bronze lantern on its chain.
  - *The Sheffield front:* five bays of triple windows between piers with the medallions at the fourth storey; shops under
    four of them (two with canvas awnings) and under the south one the hotel's doorway, a limestone surround with a cornice,
    HOTEL MONTFIELD over it. The shops on both fronts: plate glass in bronze over granite bulkheads, the doors set back,
    prism-glass transoms, sign panels on the band over them.
  - *The alley, the back and the court:* common brick with the hotel's windows on stone sills; the limestone and the cornices
    turning the corners a metre; the banking room's low back under the court. *The roofs:* tar over the U, the elevators'
    penthouse, the boiler's chimney in the court's corner.
  - *After dark* the shops and their signs light at dusk (about a third of them stay dark), the lantern in the arch and the
    lobby through the doors' glass, HOTEL MONTFIELD over the hotel's door; the hotel's rooms light one by one, the offices of
    the second and third storeys stay mostly dark.
  - ESTIMATED from the photographs: the heights (the shops to 4.2 m under their sign band to 5.0 m, the shallow cornice 11.6
    to 12.0 m, the deeper one 15.1 to 15.6 m, the frieze 21.5 to 22.6 m, the parapet 24.1 m, the pavilion's 25.6 m, the
    penthouse 26.4 m); the bays' projections; the windows' sizes; the arch (4.9 m wide, its springing 7.35 m, its crown 9.8
    m); the court (11.6 by 12.5 m); the skylight's size. ASSUMED: the elevators' penthouse and the chimney; the shops'
    fronts, signs and awnings (no photograph of 1950 was found); the hotel's sign (none of 1950 is known); no clock (none is
    known); the windows of the alley, the back and the court. Not known: what the banking room held in June 1950; it is drawn
    as an entrance with its lantern lit.
- **The records and the scene.** The Vic's record moves to its outline's centre (41.9395213, -87.6537443; it was 41.93952,
  -87.65375) and the bank's to its (41.9396795, -87.6544515; it was 41.93968, -87.65445; its year now 1928, the building's,
  for 1929, the bank's opening). The Vic's lowest tier leaves out the outline's east 4.2 m along the 'L', so that
  `tools/build_skyline.py` no longer moves the record (it moved it 4 m clear of the tracks); the model stands the back wall
  where the outline has it, 3.35 m from the centre of the 'L''s west track and 0.95 m clear of the structure's girders; the
  towers stand 0.25 m out from it (0.7 m clear), and the oriels and the board's lamps at most 0.85 m, from 9.2 m over the
  street (3 m over the rails) up, 1.1 m clear of a train's side. The name boards move with the records (the bank's to 26.4 m,
  the Vic's to 25.3 m; 61 m apart, so both still show). The scene needs nothing new: by `tools/build_scene.py`'s rules the
  old tiers and the new clear the same, OpenStreetMap ways 210326354 (the Vic) and 210326384 (the bank) and the block from
  the photographs inside the Vic's outline (a garage in `data/reconstructed_survey.json`), and nothing comes back. The lot
  south of the bank (3128-3140 N. Sheffield Avenue; today's building there, OpenStreetMap way 210326243, was built in 2009,
  the assessor's year) stays empty; what stood there in 1950 was not looked into.
- Seen from 4.5 to about 7 km off and from high up (200 m), the bank's masses are hidden under the distant ground, which
  `src/world.cpp` draws in the near layer over the far one and leaves out only along the track's own strip (55 m either
  side); the Vic, inside the strip, shows. Beyond 7 km both show whole. (Lower down, the distant ground covers less of a
  building's height, but how much it hides from a train was not checked.)

## The Wilson Avenue shops and lower yard, and the Sheridan Plaza Hotel (0.2.50)

The North Side 'L''s Wilson Avenue shops and yard, beside our track 4 between Montrose and Wilson Avenues, and the Sheridan
Plaza Hotel, 300 m east of the 'L' at Sheridan Road and Wilson Avenue, until now boxes, are modelled as they stood in June 1950
by `src/wilson.cpp` (MODEL_WILSON_SHOPS, MODEL_SHERIDAN_PLAZA, kinds 30 and 31; the records' `"model"` blocks in
`data/prominent.json`). The yard's tracks are laid with the line's other side tracks (`data/wilson_yard_1950.json`,
`tools/wilson_yard.py`). Triangles, close and far: the shops and the yard's furniture 12,839 and 1,183, the hotel 23,890 and
2,038.

Sources:
- chicago-l.org, "Wilson Shops and Yard" (operations/yards/wilson.html): the Northwestern Elevated's shops of 1900-01, a
  two-level complex; "a massive four-track, three-story" brick inspection and repair shop "on the elevated level", offices
  in its upper storeys, 39,205 sq ft; a small storage yard on the upper level; the lower yard (105,200 sq ft) reached by two
  ramps; the alterations of 1960 (the upper windows bricked in, the lower sash glass block); burned in 1996. Its photographs:
  Montrose looking north (the 1910s), the shops from Montrose (about the 1940s), the yard looking north-east (1967).
- chicago-l.org, "Wilson" (stations/wilson.html): Lower Wilson, the loop of 1907 and the stub terminal of 1917, "two
  platforms and three tracks", reached by "the existing ramp to the lower yard on the east side of Wilson Shops"; closed to
  passengers on 1 August 1949, the platforms taken down later. Graham Garfield's track maps of about 1947 and 1985 (reprinted
  from First & Fastest): the elevated yard tracks east of the main line, Lower Wilson's platforms between the 'L' and the
  McJunkin Building, three stub tracks west of the main line by Wilson tower, the freight interchange's incline on the west
  side.
- chicago-l.org, "Montrose Tower" (operations/towers/montrose.html): its plant of 1913 had turnouts off tracks 2 and 4 into a
  two-track curved alignment, a switch into the upper yard and the two-track ramp; the ramp's switches were taken out between
  December 1951 and November 1952, so they were in service in June 1950. "Wilson Tower" (operations/towers/wilson.html)
  controlled the yard's north end.
- The ISGS air photograph of Cook County, 1938-39 (IL_Cook_1938_39), laid over our route's own tracks: the shop east of the
  main line between Montrose and Sunnyside, the curved leads at Montrose, the fan of tracks east of the shop, the band of
  tracks north of Sunnyside to Wilson Avenue, the backs of the Broadway lots and the McJunkin Building.
- For the hotel: the National Register nomination (1980; archive.org `NationalRegisterNominationsForChicago`, the Sheridan
  Plaza Hotel): Walter W. Ahlschlager, 1919-21, fronting "about 225 by 130 feet"; a two-storey base (the lobby, lounges,
  dining rooms and shops) richly clad in white terra cotta; ten floors of rooms "a reverse letter F in plan"; brown face brick;
  slender "towers" of continuous terra-cotta mouldings with gargoyles and cartouches at the wings' ends and the north-west
  corner, pinnacles on them "originally"; little balustrades at the eleventh floor; urns on the Wilson Avenue roof line and over
  the middle of the west front; barrel-vaulted roofs over the lobby and the banquet room; the main entrance on Sheridan Road
  with niches and a shield held by chimeras; the six-flat on the south-east corner, "not razed until much later". A
  photograph of 1959 (theclio.com, entry 172653): the vertical SHERIDAN PLAZA sign down the corner over Sheridan and Wilson,
  the shops and the arched windows, the six-flat with a cleaner's shop. Wikimedia Commons, "Sheridan Plaza Hotel.JPG"
  (2010). OpenStreetMap way 210382115 (the site, turned 1.1 degrees off the map's grid).

- **The yard's tracks** (`data/wilson_yard_1950.json`: each track a line of points from where it leaves another track to its
  bumping post, with notes, sources and what is estimated). Positions s along our line and distance east of track 4:
  - *The upper level, on steel at the main line's own height* (rail 186.37 m, 6.3 m over the ground): the south lead off
    track 4 at s = 20098, just north of Montrose Avenue, curving north-east on a radius of about 45 m across the shop's south
    end, its tail upper storage track 2 (141 m, to s = 20221, 52 m east); upper storage track 1 off it (73 m); the shop's ladder
    off track 4 at s = 20360, beside Wilson station's south end, running south-east at 22 degrees (203 m, its tail shop track
    4), and shop tracks 1 to 3 off it (182, 167 and 148 m); the four shop tracks enter the shop's north end 6 m apart and end
    at bumping posts inside it.
  - *The ramp*: two tracks off the south lead at s = 20135 and 20139, on the lead's steel for their first 22 m, then down at 3.5
    per cent (with vertical curves of 30 m) on fill between concrete walls along the shop's east wall, on the ground from about
    s = 20323, at the lower yard's level from about s = 20338; they swing west past the shop's north-east corner into Lower
    Wilson as its middle and east tracks (279 and 272 m, their bumping posts at s = 20404 and 20400, 11.2 and 15.4 m east of
    track 4).
  - *Lower Wilson*: its west track off the middle one at s = 20350, along the island platform to s = 20442, 5.0 m east of track
    4 (92 m). All the ground track lies at one level on one cinder bed (rail 180.47 m: the median of the ground under it,
    plus 0.45 m).
  - In all nine tracks, 1,631 m. Every track starts at a switch (on track 4 or on the lead it leaves) and ends at a bumping post.
- **How they are laid**: `tools/build_branches.py` calls `wilson_yard.add()` just after the North Shore's branches (three
  lines; nothing else in the script is changed), and draws what it returns as it draws any other side track. The yards of the
  hand-drawn files (`data/yards_1950.json`, `data/grant_park_1950.json`) are laid as chains at one level; this yard needs its
  heights given (the upper tracks at our rails' height, the ramp's profile), so each track is handed over as an explicit run:
  its first point put on the track it leaves (the difference eased out over 20 m), resampled at the script's pitch, flagged
  steel (upper level and the ramp's first 22 m), walled fill (the ramp above the ground) or yard (the ground), with heights of
  its own. The script's later passes then treat them as any other track: the switches are eased into curves with long common
  ties, the stubs kept, bumping posts at their ends. `tools/build_cta_paths.py` was run again: its paths are unchanged (the yard
  is all stubs).
- **Left out**: the lower yard's tracks under the upper level and the shop's substructure; the second lead off track 2, which
  crossed tracks 3 and 4 on the level; the three stub tracks west of the main line by Wilson tower; the freight interchange's
  incline on the west side (all on the 1947 map).
- ESTIMATED: every track's line (to about 5 m: the 1938 photograph laid over our route's tracks); the switches' places on track
  4 and the ladder's angle; the number of upper storage tracks (two) and their ends; where Lower Wilson's west track leaves the
  middle one; the ramp's grade and length. ASSUMED: the ramp's concrete-walled fill; the cinder bed's one level.

- **The Wilson shops** (`wilson_shops`):
  - *The plan*: 29 m wide (four tracks at 6 m) and 130 m long, s = 20142 to 20272, its west wall 3.5 to 4.9 m clear of track 4,
    its north end on Sunnyside Avenue's line, its south-east corner curved (a radius of 41.5 m) 3.5 m inside the ramp's west
    track where the leads sweep past; three storeys of offices over its south 14 m.
  - *The shop*: red-brown brick on the steel at the main line's level, the floor at the deck; walls of brick piers to bays of
    3.9 to 4 m, each with a corbelled cap, a stone impost at the deck and a downpipe on every fourth; two tiers of factory sash
    (the lower trackside sash and the upper windows, both still open in 1950) with stone sills and soldier courses over them,
    a stone belt between the tiers, the corbelled cornice; under the deck the substructure's dark openings between piers; the
    north end's four doors on the four tracks, a lamp inside each; a low gabled roof with a glazed monitor along its ridge,
    round ventilators on the monitor and five small chimneys; the floor's underside over the dark below.
  - *The office storeys*: three storeys over the shop floor at the south end, the corner by the main line rounded, the east
    side curved with the shop's; windows in pairs with striped awnings, the door on the south face at the deck, cornice and
    parapet, a chimney; the boiler's steel stack beside them.
  - *Lower Wilson*: the island platform (54 m) between the west and middle tracks and the side platform (52 m) east of the
    east track, at car-floor height, concrete and timber, each with a gabled timber canopy on posts; their lamps dark (closed).
  - *The yard*: six lamps on posts, lit after dark; four old wooden cars standing on the upper storage tracks; a laid-up train
    of four wooden cars on Lower Wilson's middle track and two more on its west track (the morning's Evanston Express trains
    that ended at Lower Wilson to lay up: docs/CTA_ROUTES_1950.md).
  - *After dark*: the offices one by one, a quarter of the shop's windows and the monitor (a night shift), the door lamps, the
    yard's lamps.
  - ESTIMATED: the heights (against a storey of about 3.5 m on the photographs): the deck 6.3 m over the ground, the eaves 9.2
    m over the deck, the ridge 11.0 m, the monitor 12.9 m, the office storeys' roof 15.0 m, the stack 27 m; the shop's width
    and its north and south ends; the bays; the platforms' lengths and widths. ASSUMED: the soldier courses, the belt, the
    ventilators, the downpipes, the door lamps; the awnings; the platforms' canopies and that their lamps were dark; which
    cars stood where, and that the laid-up train stands all day.
- **The Sheridan Plaza Hotel** (`sheridan_plaza`), 4601-4613 N. Sheridan Road and 936-956 W. Wilson Avenue:
  - *The plan*: the site 68 by 40.5 m (OpenStreetMap); the base over all of it but the six-flat's corner (17.7 by 19 m); the
    ten floors in a reverse F: the range along the alley (16 m deep), the Sheridan Road wing (20 m) and the middle wing (17 m)
    south to Wilson Avenue, the court between them (13 m) open to the south.
  - *The base*: white terra cotta on both street fronts: shops between piers under awnings and a sign band, the lounge's and
    dining rooms' round-arched windows on the second storey, a belt, the cornice and parapet, urns along the Wilson Avenue
    roof line; the main entrance in the middle of the Sheridan Road front, a frontispiece with niches and a shield, a marquee;
    the alley side and the east end in common brick; the lobby's barrel roof in the court, a balustrade along the court's
    front, the banquet room's barrel roof behind the six-flat.
  - *The floors of rooms*: brown face brick on the street fronts, common brick on the alley and east sides; storeys of 3.05 m,
    a window to each bay; the terra-cotta towers at the wings' south ends and the north-west corner: piers between the bays,
    arched heads at the third floor, spandrels, cartouches and gargoyles at the top, a frieze; little balustrades under the
    eleventh floor's windows on the street fronts; urns over the middle of the west front; the parapet; pinnacles on the
    towers' roof lines; three penthouses on the roof.
  - *The six-flat*: three storeys of red-brown brick, two shops and the flats' door on Wilson Avenue, two bay windows over
    them, a cornice; windows on its east and north sides.
  - *The sign*: SHERIDAN PLAZA, its letters one over another, down a dark panel 1.9 m wide standing off the corner over
    Sheridan and Wilson from the third floor to the roof, its face to the south-west, on brackets, with a border of lamps; the
    letters in lamps.
  - *After dark*: the rooms one by one (about 55 per cent), the shops and the arched windows at dusk, the sign.
  - ESTIMATED (the photographs of 1959 and 2010 and the air photograph): the shops 5.4 m, the base's top 10.5 m, the roof 41.0
    m, the parapet 42.3 m, the pinnacles to 45.5 m; the wings', the court's and the range's widths; the bays (2.5 to 3.4 m);
    the six-flat's size; the penthouses. ASSUMED: the pinnacles still standing in 1950 (gone by 1980); the sign's place, size
    and that it stood and was lit in 1950; the marquee; the six-flat's shops and bay windows; the court's balustrade; the brick
    colours; the windows of the alley side.
- **The records**: the Wilson shops' record moved from 41.9635, -87.6583 (75 m west of the 'L') to the shop's middle,
  41.962881, -87.657004; its year 1901, height 17.5 m and top 33.3 m (the stack), plan 29 by 130 m, brick-red walls (they were
  1900, 13 and 13 m, 24 by 100 m, grey); six ground tiers over the shop and its offices, 7.4 m and more clear of track 4 (so a
  strip along the shop's west wall is not covered by them). The model's frame runs along the main line, 10.8 degrees off the
  grid. The Sheridan Plaza's height is 42.3 m and its top 45.5 m (they were 44 and 46 m); its tiers now follow the reverse F
  (the old ones put the range on Wilson Avenue and the wings to the north) and the six-flat. The name boards move to the new
  tops. Neither model is moved off the tracks by `tools/build_skyline.py`.
- **The merge**: `src/gen/branches.cpp` must be made again (`python3 tools/build_branches.py`) once this and any other change
  to the script or its inputs are merged: the new runs come before the script's later tracks, so the rows after them shift.
  `src/gen/skyline.cpp`, `src/gen/placards.cpp` and `data/landmark_sources.csv` likewise from the merged records.
- **The scene** (`tools/build_scene.py`, not run for this):
  - Buildings and trees are kept off side tracks by `on_other_track` (5.5 m from yard track, 7 m from steel) and trees 5 m
    from any track, so once `src/gen/branches.cpp` has these tracks the rebuild keeps both off them. No building of the present
    scene stands within 12 m of them (the nearest, a stand-in for a roof on the 1938 photograph just south of Sunnyside's line,
    54 m east of track 4, is 12.6 m from the ramp's east track: probably a yard building, drawn as a flat). None stands under the new ground tiers, and none was held off by the
    shops' old tiers west of the 'L', so no building comes back.
  - The yard's ground: `data/wilson_yard_1950.json` gives its cinder ground of 1950 ("ground": an outline from the 1938
    photograph). Added to the 1950 yards' outlines, two lines after `YARDS50_XZ` is made,
    `_wy = json.load(open(os.path.join(ROOT, 'data/wilson_yard_1950.json')))` and
    `YARDS50_XZ.append(np.array([proj(a_, b_) for a_, b_ in _wy['ground']['poly']]))`, it makes the ground cinders, takes
    out the trees on it (today's scene has three there, all within 5 m of the new tracks; more stand just east of it along
    today's Sunnyside Avenue) and any undated building, and drops any street whose middle lies in it.
  - Sunnyside Avenue: today's way 185490144 runs from the 'L' east across the old yard to Broadway and on to Sheridan Road;
    in 1950 it ended at the yard (the ramps cross its line at s = 20275). Its middle lies on Broadway, so the rule above keeps
    it: the piece west of Broadway must be cut (or the way dropped and its part east of Broadway kept).
  - Broadway's west side between Montrose and Sunnyside: the 1938 photograph shows a large roof there, 62 to 90 m east of
    track 4 between about s = 20160 and 20235, which the scene now leaves as lawn; and on Montrose's north side, 20 to 60 m east of track 4, a roof whose stand-in
    (a one-storey store) the yard's outline keeps out.
  - The McJunkin Building's record (four boxes on the map's grid) stands 5.7 m from Lower Wilson's west track's end and 5.8 m
    from the east track; nothing needs moving, but its boxes' corners step toward the platforms.
- **The lay-up trains** are not run: the cars standing at Lower Wilson are part of the model. To run them,
  `tools/build_cta_paths.py` would need a morning Evanston Express whose path ends on Lower Wilson's middle track (round the
  Loop, north on track 4, off at the south lead's switch and down the ramp), and `src/cta.cpp` a course that ends at a bumping
  post: the train stopping short of it and staying there, rather than leaving the drawn track, with the model's standing
  train taken away. Their afternoon trips out would need the second lead off track 2, not laid, or a reversal on track 4;
  where they re-entered service is not known (docs/CTA_ROUTES_1950.md).

## The North Shore Line's Harrison Street shops and yard, Milwaukee (0.2.50)

The North Shore's Milwaukee car shop and yard on the north bank of the Kinnickinnic River, east of the main tracks where
they curve off the river bridge into South 5th Street, as they stood in June 1950: the yard's tracks and switches, the
trolley wire over them, the shop buildings, and a few cars standing in the yard. The shops were razed about 1968; the
site is now St. Augustine Preparatory Academy's playing field.

- **Sources.**
  - The Milwaukee County air photograph of 1951 (`aerial_1951`, 0.5 m pixels; the tiles in `build/wis/air1951/`), for
    where every track lies and ends, the buildings' outlines and, from their shadows, their heights. The sun stood about
    28 degrees up in the east (a car's shadow), so a shadow is 1.88 times its wall's height. Registered against today's
    streets to about 2 m.
  - CERA Bulletin 107, track map 26 ("Harrison", page 187 of the scans at trainweb.us; not committed), with its list of
    the tracks in the east yard from north to south: the wye (its north leg laid before 1919, its south leg about 1923),
    the substation track (before 1912), car barn tracks 4, 3 and 2 (1908, realigned about 1923), car barn track 1 (1908,
    once part of a wye whose north leg went about 1923), four storage tracks (trailer loading), the material track, the
    store house track (before 1916) and a storage track. West of the main tracks: the Merchandise Despatch tracks 1 and
    2 (before 1919), the team tracks (between 1919 and 1924, gone by 1963), the Harrison northbound and southbound
    sidings and crossover (about 1923), a puzzle-switch crossover, the West track (1923-24), the Milwaukee Crushed Stone
    Co.'s trestle track (1922-1957) and the Kinnickinnic platform (about 1924-1951). The map puts the Merchandise
    Despatch house on the west side at Harrison Avenue.
  - Photographs of 1947-1953 on The Trolley Dodger (three posts, in the record's sources) and on Don's Depot (`dr3213`):
    the shop's red brick walls with round-headed windows between pilasters, stone sills and coping, the stone
    letterboard over the doors ("Chicago and Milwaukee Electric Railway 1908"), the substation's door braced with
    crossed timbers, tall glazed shop doors; ground-throw switch stands on long head-block ties; tall wooden poles with
    crossarms and span wires; the two-storey dark clapboard building and the freight shed west of the tracks at Harrison
    Avenue; trailers in the lot west of the tracks ("Devitt Cartage", 1961).
- **Our main line here.** Laid over the 1951 photograph, our two tracks through the curve south of the yard lie east of
  the photographed ones: about 9 to 11 m from 145,850 to 146,000 m along our line, 5 m at 146,075, 2 m at 146,125, and
  they agree from 146,150 m and up 5th Street (to half a metre). It is not corrected here (the route's geometry is
  `tools/build_route.py`'s). The yard's ladders leave our track, so the throat is up to 10 m shorter than it was; if the
  curve is corrected, `data/harrison_yard_1950.json`'s switch places (the ladders' are found anew each run, the wye's
  are given) need a look.
- **The tracks** (`data/harrison_yard_1950.json`, laid by `tools/harrison_yard.py` from `tools/build_branches.py`, which
  writes them into `src/gen/branches.cpp` with the other side tracks). Fifteen tracks, 1,800 m in all, every one a yard
  track (code 3) that starts at a switch and ends at a bumping post or on another track:
  - Every body track runs due east at the latitude read off the photograph (to about a metre) to its end: the four car
    barn tracks through the shop's west doors to bumping posts 3.5 m short of its east wall; the substation track into
    the substation hall; the shop side track along the shop's south wall (not in CERA's list: ASSUMED a storage track);
    storage tracks 1 to 4, the material track and the store house track to bumping posts east of the store house; the
    southernmost storage track along the river bank. The photograph shows seven tracks with cars between the shop and
    the store house where CERA's list has six; all seven are laid, and which was the material track is ASSUMED.
  - Four ladders leave our northbound track by turnouts to the right, at about 145,996 m (the storage lead), 146,017
    (the south lead: the store house, material and storage 4 tracks), 146,033 (the middle lead: storage 1 to 3 and the
    shop side track) and 146,060 m (the north lead: the car barn tracks and the substation track). Each curves at 45 to
    55 m radius round to its heading, and its tracks come off it by turnouts and curves of 35 to 40 m radius, the
    switches 7 to 8.5 m apart. The photograph shows the fan meeting the main line in two sheaves, about 146,030 and
    146,080 m. The ladders are ESTIMATED: the photograph is too coarse to show a switch.
  - The wye: its north leg leaves our northbound track at 146,168 m, facing south, and curves at 26 m radius round to
    the east to its tail, which ends at a bumping post north of the substation; its south leg leaves our northbound
    track at 146,095 m facing north and curves (59 m radius, the one that brings it there) onto the tail.
  - The switches are the world's own: a track's first point lies on the track it leaves, with long common timbers.
  - One level, one bed: the yard lies in one plane, sloping with our line down towards the river. Every point is at the
    height of our own rails where our line is level with it (the same latitude), so every body track is level from end
    to end, a ladder climbs about 1.3 per cent with our line, and at each switch both tracks are at one height (the body
    tracks from 194.6 m, the southernmost storage track, to 195.9 m, the wye's tail). The yard's tracks (flag 262144)
    lie on a cinder bed 5.2 m to each side of the track (the other yards' bed 3.3 m), so that neighbouring beds run
    together.
  - The ground (`src/world.cpp`, `yard_cap`): within 50 m of the yard's tracks the ground is lowered to the bed's level
    (0.6 m under the rails nearby) out to 14 m from the nearest track, then rises no steeper than 1 in 2.5; it is never
    raised. Ground within 18 m of a yard track, east of our line, is coloured as cinders. This applies in the strip
    along the line, its formation excepted, and in the ground tiles beyond.
- **The wire.** One trolley wire over each yard track at the project's contact wire height (6.3 m over the rail, the
  figure ASSUMED for the whole line), carried into the shop over the four door tracks and into the substation, and over
  a switch on to meet the wire of the track it leaves. It hangs from 19 cross-span wires (the data file's `spans`,
  written as `HARRISON_SPANS` into `src/gen/branches.cpp`; drawn by `harrison_spans` in `src/world.cpp`): over the body
  tracks spans running north and south about 25 m apart, from eyebolts in the shop's south wall to poles beside the
  store house track, and two over the southernmost storage track; inside the shop three, wall to wall under the roof;
  one from a pole to the shop's north wall over the substation track; two at the wye's tail; and across the throat two
  lines of spans on poles set between the tracks where they stand far enough apart. Every yard track a span crosses
  hangs its wire from it by a 0.3 m hanger; the span ends 0.9 m above the highest wire under it. A pole is wooden, its
  top 2.5 m above that wire (about 8.8 m over the rail), with a crossarm and two pins for feeders, a guy against the
  span's pull and a strain insulator in the span; a wall end is an eyebolt with a strain insulator. Every pole stands at
  least 2.6 m from a track's middle and clear of the buildings. ASSUMED: the spans' places and spacing, the poles'
  height and fittings (the photographs show tall wooden poles with crossarms and span wires, but not enough to place
  each one; the air photograph shows neither).
- **The buildings** (`src/harrison.cpp`, kind `harrison_shops`; the record in `data/prominent_wis.json`, now at the car
  shop's middle, 42.99656, -87.91626, from -87.91636). Plans traced on the 1951 photograph with each shadow left off;
  heights from the shadows.
  - The car shop, 77 x 21.5 m, its parapet 8.4 m over the floor (its shadow 15.8 m): red brick, fifteen bays of
    round-headed windows between pilasters along the south wall, five on the north wall west of the substation, four in
    the east end; stone sills, water table and coping, a corbelled band with dentils, plinths at the piers, downspouts.
    The west end has four open track doors 4.1 m wide and 6.7 m high with steel lintels, their glazed leaves folded back
    inside, gooseneck lamps between them, and the stone letterboard over them lettered as the original was. A low tarred
    roof behind the parapet with five skylights and five ventilators along its middle (the light and dark marks down it
    on the photograph). Inside, seen through the doors: the floor at the rails, pits, lamps over each track, trusses,
    workbenches and two steel coaches standing on the door tracks.
  - Against its north side the substation hall, 25.5 x 16.5 m and 8.8 m (its shadow), with round-headed windows, the
    substation track's braced door and a round-headed window in its west end; the rooms east of it, 22 x 16.5 m, 6.6 m
    high (ESTIMATED), with a chimney.
  - The store house south of the storage tracks, 30.5 x 15 m, eaves 4.4 m and ridge 6.7 m (its shadow 12.5 m), light
    painted with white trim, three loading doors with docks to the store house track and lamps over them, a stove's
    chimney. West of it the material yard: stacked ties, a rack of rails and wheel sets (the photograph shows piles of
    material there).
  - North of the yard on Klondike Street a one-storey building, 49.5 x 15.5 m and 5.3 m (its shadow), light walls with
    tall steel sash, doors with lamps over them, a flat roof. An earlier reading took it for the Merchandise
    Despatch house; CERA's map puts that house west of the tracks at Harrison Avenue, so this building's use is NOT
    FOUND.
  - West of the main line at Harrison Avenue: a two-storey frame building of dark green-grey clapboard with white trim
    under a hipped roof (7.2 x 16 m, eaves 6.4 m) and, south of it, a long freight shed, a dock 1 m high under a roof on
    posts (7.2 x 31 m; the roof 3.8 to 4.3 m over the ground, its shadow about 7 m), by the Merchandise Despatch tracks.
  - Close to, a switch stand at every switch of the yard: head-block timbers, the stand, a red and green target and a
    lamp lit after dark, on the side away from the diverging track.
  - After dark (an opaque vertex's alpha is its lamp's threshold): about half the shop's windows lit, the open doors and
    the lamps inside, the lamps over the doors, every switch stand's lamp.
- **Cars standing in the yard** (`data/harrison_yard_1950.json`'s `cars`, written as `HARRISON_CARS` into
  `src/gen/branches.cpp`; drawn in `src/sim.cpp` with the North Shore's own car meshes, as the branch trains' cars are):
  seven steel cars, two on storage track 1, three on storage track 2 and two on storage track 3, the first of each 2 m
  short of its bumping post, their lamps out, within 3.5 km. The photograph shows strings of cars there; how many stood
  on a weekday morning in June 1950, and which, is ASSUMED.
- **ESTIMATED and ASSUMED.** ESTIMATED: the ladders and every switch's place; the rooms' height (6.6 m); the shop's roof
  (7.6 m at the walls, 8.25 m along the middle); the colours (red-brown common brick, stone trim, tarred roofs, light
  painted store house and Klondike Street building, dark clapboard frame building); the frame building's and freight
  shed's places and sizes; the doors and windows of the store house, the Klondike Street building and the rooms; the
  material yard. ASSUMED: the shop's inside (pits, lamps, trusses every 6.4 m, the benches, the two coaches and their
  dark green); the east end's four windows; the shop working nights; the lamps over the doors; the wire's height, the
  spans, poles and fittings; the cars standing in the yard; the shop side track's use and which track was the material
  track. NOT FOUND: the Klondike Street building's use (the year built is the letterboard's, 1908).
- **Triangles** (counted natively with `skyline_build` for the record's model): close to (within 4.5 km) 15,260, far
  1,081. The yard's tracks, wire, spans and poles are the world's and are not in these counts.
- **Shared code changed.**
  - `tools/build_branches.py`: three additions, nothing reordered. After the `yards_1950` block, the Harrison yard's
    chains are appended (marked as having their own geometry, so not moved onto the map's); before the rows are written,
    `harrison_yard.finish(runs, ...)` flags the yard's runs (262144) and sets their heights; in the `branches.cpp`
    writer, `harrison_yard.spans_cpp(...)` adds the spans and cars tables. All only on the main line (`if not LINE`).
  - `src/scene.h`: `YardSpan`, `HARRISON_SPANS`, `YardCar`, `HARRISON_CARS`.
  - `src/world.cpp`: the yard's ground (`yard_cap` in `world_ground`, `build_terrain` and `build_tile`; the cinder
    colour in `ground_colour`), its contact wire, its cinder bed's width and colour in `build_branches`, and
    `harrison_spans` called from `build_section` (main line only).
  - `src/sim.cpp`: `yard_car` and two loops drawing the standing cars (opaque and glass passes), after the branch
    trains', main line only.
- **What the merge and the scene rebuild need.**
  - `src/gen/branches.cpp` is generated: after merging `tools/build_branches.py` with the other changes to it, run
    `python3 tools/build_branches.py` again rather than merging the file (the yard's rows sit in the middle of
    `BRANCH_RAILS_MAIN`, so every later row's indices move). Likewise run `tools/build_skyline.py` and
    `tools/build_placards.py` again for `src/gen/skyline.cpp`, `src/gen/placards.cpp` and `data/landmark_sources.csv`.
  - The scene rebuild (`tools/build_scene.py`) keeps other buildings and trees off the record's six ground tiers and its
    grounds (the yard from the main line to the shop's east end, the river bank to the wye). Nothing of today's stands
    on the shop's site (St. Augustine Preparatory Academy's playing field since 2017); the school's building west of the
    tracks (way 663553240) is already left out, having no year in the assessor's records and not showing on the 1951
    photograph. Three of the scene's stand-ins go: the freeway stand-in where the frame building stood (-7463), and two
    photo-survey stand-ins on the lot west of the main line (-27890, -27901). Fourteen more photo-survey stand-ins on
    that lot stay (`data/reconstructed_survey.json`: -27891 to -27900 and -27902 to -27905, about 42.9968-42.9973 N,
    87.9175-87.9180 W): the 1951 photograph shows parked semitrailers and autos there, not houses. They should be taken
    out (by tracing the lot as a yard for `tools/build_photo_blocks.py`, or by hand); that is not done here.
  - The world's ground changed near the yard: `make test` (or at least driving 145,500 to 146,500 m both ways) at the
    scene rebuild.
- **Not done.** The tracks west of the main line (the Merchandise Despatch and team tracks, the Harrison sidings and
  crossovers, the West track, the crushed stone trestle track, the Kinnickinnic platform) are not laid, nor the trailers
  standing in the lot there.

## The Howard and Norshore Theatres (0.2.50)

Two theatres on the south side of Howard Street by the 'L''s Howard terminal, until now boxes from the first list of
landmarks, are modelled as they stood in June 1950 by `src/howard_theatres.cpp` (`MODEL_HOWARD_THEATRE`, kind 33, and
`MODEL_NORSHORE`, kind 34), each drawn whole within the near skyline's 4.5 km and as its masses beyond (triangles close and
far, counted by a native program that builds both meshes: the Howard 16,257 and 1,151, the Norshore 16,090 and 1,072). The
same program finds no two faces of different colours lying in one plane and overlapping, in any of the four meshes (the old
boxes did: the Norshore's auditorium and stage house were both 40 m wide, and their side walls flickered). Both records now
stand at their plans' centres with `"model"` blocks (the street grid 0.59 and 0.48 degrees off the frame's axes). The 1938-39
air photograph stands 4 to 6.5 m east of today's maps here (its edges against the 2018 photograph's): what is taken from it
is shifted 6 m west at the Howard and 5 m at the Norshore.

- **The Howard Theatre** (1917, Henry L. Newhouse; Balaban & Katz's soon after; 1,625 seats; closed 1975; the auditorium razed
  in 1999, the front block kept), 1621 W. Howard St., in the Howard Theatre Building (1615-47), which runs along the south side
  of Howard Street from the 'L''s embankment east to Marshfield Avenue. Sources: Cinema Treasures, theatre 989 (its history and
  comments; photographs: the front on a postcard of the 1920s, the front from the north-west in the 1920s, 1927 from the east,
  December 1929 at night, the 1940s and the mid 1950s from the 'L' platform, 1962, the back from the tracks in the 1960s,
  2017); the colour photograph of about 1950 on theatre 964's page (the lanterns seen over the 'L' from the west);
  OpenStreetMap way 209957494 for the front block; the 1938-39 air photograph (ISGS) for the auditorium.
  - *The plan:* the front block is OpenStreetMap's (77 by 19 m), the theatre's front 15.8 m wide in its middle with the lobby
    block 4.5 m deeper behind it; its south-west corner by the embankment is cut back to 4.7 m from the track (today's outline
    comes within 2.4 m of the scene's track, and the embankment's wall stands 4 m out). The auditorium as the air photograph
    shows it: behind the east wing, its east wall on Marshfield Avenue's building line, its west wall along the embankment 12
    to 23 m from the track, its axis along the 'L', the stage and its fly tower at the south-east end (the fly tower's north
    wall where its shadow falls across the auditorium's roof, the sun to the south).
  - *The front block:* three storeys of shops and flats in red-brown brick and white terra cotta: shopfronts with sign boards
    and awnings, windows in white surrounds (cartouches over some), quoins, a frieze, a dentil cornice and a parapet with
    urns; the return on Marshfield Avenue with a corner shop; the end and the cut corner by the embankment; the backs in
    common brick with wooden back porches and a fire escape.
  - *The theatre's front:* the great arch between two brick towers with white quoins and cartouches. Under the arch the doors,
    the box office and poster frames below the marquee; over the marquee the brick tympanum, recessed, with a triple window
    and an eagle; the arch's band latticed, with lozenges; over it the crest, HOWARD THEATRE round its outer band and a finial
    at 16 m. On the towers the domed lanterns: an octagonal drum with arched openings, a white ribbed dome, a little lantern and
    a finial at 21.6 m. They are on the photograph of about 1950 and gone in that of the mid 1950s.
  - *The vertical sign* (the photographs from the 'L' of the 1940s and the mid 1950s, and 1962): HOWARD a letter over another
    on both sides of a dark blade standing out from the arch's west side, the letters and the edges in bulbs, a white rim
    and lozenges between the letters, a crown and a finial on top, struts back to the front.
  - *The marquee* (the photographs of the mid 1950s and 1962): a box over the pavement, HOWARD in lights on a dark red panel
    between rows of red bulbs in the middle of its face and a board either side (BARGAIN MATINEES; DAILY TO 6, SAT. TO 5, as in
    the mid 1950s), boards on its ends, bulbs all round and under it, rods back to the front.
  - *The auditorium and the stage:* walls of common brick with pilaster strips and a coping, exits and fire escapes on
    Marshfield's side, billboards on the wall toward the 'L' (the 1960s), the fly tower with louvres; flat roofs with a
    skylight and ventilators; the boiler room's chimney.
  - *After dark* the marquee's bulbs, boards and HOWARD, the vertical sign's letters and edges and the lanterns' ribs (in bulbs,
    as in December 1929) light at dusk; the lobby glows through the doors, the shops light, the flats one by one.
  - ESTIMATED: the auditorium's plan and the fly tower's place; every height (the block's parapet 13.75 m, the towers 14.8 m,
    the crest 16 m, the lanterns' finials 21.6 m, the auditorium's walls 15.8 m, the fly tower 21.8 m, the chimney 34 m);
    the vertical sign (a blade 0.56 m thick standing 2.25 m out, 6.7 to 20.9 m, its finial to 22.2 m); the marquee (14 m long,
    4.3 to 6.3 m, 2 m out); the windows' and shopfronts' sizes. ASSUMED: the marquee of the mid 1950s already there in June
    1950, with the face's texts of the mid 1950s and AIR COOLED on its ends; the lanterns' ribs lit in 1950; the shops' names
    but those of a bakery, a hosiery shop and a food shop on the east wing (the photograph of the 1940s); the billboards in
    1950 and their posters (no lettering); the back porches (wooden, grey) and the fire escapes; the auditorium's openings,
    the skylight and the ventilators.
- **The Norshore Theatre** (1926, Rapp & Rapp for Lubliner & Trinz, run by Balaban & Katz; opened 17 June 1926; 3,017 seats;
  closed 1957, razed December 1960), 1749 W. Howard St., on the south side between the Howard Bowl (west) and the North Shore
  National Bank (east, at Hermitage Avenue), 120 m west of the 'L'. Sources: Cinema Treasures, theatre 964 (its history and
  comments: the white tile work, its place between the Howard Bowl and the bank, the Ship restaurant; the rendering of 1925;
  photographs of 1926 from the east, from the west and of the front, 1926 and about 1930 at night, about 1950 in colour from
  the west and from the east, 1955 from Clark Street, the bank in the mid 1950s, 1960 before demolition, and the site a
  parking lot on the CTA's air photograph of 1962); the 1938-39 air photograph (ISGS) for the plan.
  - *The plan:* the dark roof 42 by 61 m on the air photograph between the Howard Bowl's light one and the bank's, and the
    address (1749 falls between the Renaissance Lofts at 1791 and the Howard Theatre Building at 1615-47): the pavilion 15 m wide
    in the middle of the front on Howard Street, the wings either side 41 m (west, twelve bays) and 37 m (east, eleven bays) and
    18 m deep; behind them the auditorium, 42 by 47.5 m, and at its south end the stage house, 38 by 13 m.
  - *The pavilion:* white glazed terra cotta: the great arched window over the marquee, five lights with two transoms, in a
    broad archivolt with BALABAN & KATZ on its band; over it the crest with finials and a shield; scrolls on the shoulders; the
    doors, the box office and poster cases on a granite base under the marquee. From the shoulders rise two piers with slit
    windows, fluting and reliefs: the east one ends in a little copper-domed cupola, the west one carries the sign.
  - *The vertical sign* (the photographs of about 1950 and 1960; in 1926 the sign stood on the east pier, about 1930 there was
    one on each): NORSHORE a letter over another on both sides of a dark blade standing out from the west pier, each letter on
    its own panel edged in cream, the letters in bulbs and a row of bulbs up the front edge, a crown of cream boxes and
    scallops with a copper urn on top, a strut back to the pier.
  - *The marquee* (the photographs of about 1950 and 1960): a long box over the pavement from the pavilion's west side to the
    east wing, its face a board for the bill (west) and NORSHORE in lights between rows of red bulbs on a dark panel (east),
    boards on its ends with the slogans of the photograph of about 1950 (RELAX REFRESH, ENJOY MODERN, COOL COMFORT), the
    BALABAN & KATZ plate on top, bulbs all round and under it, rods back to the front.
  - *The wings:* three storeys of shops and offices in buff brick and cream terra cotta: shopfronts with sign boards (the Ship
    Restaurant at the west wing's west end and a liquor store by the theatre, about 1950), windows in cream surrounds between
    pilasters, a frieze with medallions, a dentil cornice and a cresting of anthemia; the west wing's end over the Howard Bowl
    a party wall of brown common brick (about 1950); the backs with fire escapes.
  - *The auditorium and the stage house:* brown common brick with pilaster strips and a base band, exits, windows and fire
    escapes; the auditorium under a low hipped roof with gutters and ventilators, the stage house with a loading door, a smoke
    vent and a chimney.
  - *After dark* the sign's letters and edges, the marquee's NORSHORE, its boards and its bulbs light at dusk; the pavilion is
    floodlit; the lobby glows through the great window, the shops light, the offices one by one.
  - ESTIMATED: the plan (above); every height (the wings 13.3 m to the cornice and 13.9 m to the cresting, the pavilion's
    shoulders 16.5 m, its crest 23.5 m and its piers 27.5 m, the auditorium's walls 21.3 m and its roof's ridge 25.4 m, the
    stage house 26 m); the sign (a blade 1.3 m thick standing 3 m out, 8.6 to 31 m, the urn to 34.3 m); the marquee (20.2 m
    long, 4.6 to 7.1 m, 3.5 m out); the windows' sizes. ASSUMED: the pavilion floodlit in 1950 (the bulbs that outlined it in
    1926-30 are not seen on the photographs of the 1950s); the bill (TWO BIG HITS, COOL COMFORT, AIR CONDITIONED: June 1950's
    is not known); the shops' names but the Ship's and the liquor store's; the auditorium's and the stage house's brick (as the
    west wing's party wall), their openings and fire escapes, and the auditorium's roof (hipped).
- **The records.** The Howard's record moves to its plan's centre (42.018963, -87.672421; it was 42.01919, -87.67242, on the
  front block, with its auditorium box 32 m north of that point, across Howard Street on the Evanston side, and the skyline
  builder moved the whole record 13 m off the tracks, which put the front box into the street). Its ground tiers now cover the
  front block, the lobby block, the auditorium and the stage, and none reaches the tracks, so the record stays where it is
  put. The Norshore's moves 8 m, from the address's interpolation (42.019, -87.6748, confidence 1) to its plan's centre on the
  air photograph (42.01895, -87.674866, confidence 3); its ground tiers are the wings, the pavilion, the auditorium and the
  stage house. The name boards move with them (the Howard's to the sign's finial, 22.2 m; the Norshore's to the urn, 34.3 m).
  The marquees and the signs end at Howard Street's kerb as the scene draws the street (13 m wide).
- **The merge and the scene.** `src/gen/skyline.cpp`, `src/gen/placards.cpp` and `data/landmark_sources.csv` are generated:
  after merging with the other landmark branches run `tools/build_skyline.py` and `tools/build_placards.py` again rather than
  merging their lines by hand. The scene is to be built again (both lines: `data/howard_dempster_buildings.csv` and
  `data/evanston_buildings.csv` carry the same buildings here) for what the new ground tiers clear and give back:
  - newly cleared: the photo survey's stand-ins -23911 and -23912 (two-storey "houses" under the Norshore's west wing), -12530
    (a one-storey store under its east wing) and -23926 (a garage of 48 m2 between the Howard's auditorium and the embankment:
    it does not stand on the model, but within the 6 m margin round the auditorium's tier). Until the scene is rebuilt the first
    three stand inside the Norshore's wings (the white house at the west wing's end in the renders);
  - still cleared: OpenStreetMap way 209957494 (the front block, which the model replaces), the stand-ins on the Howard's front
    (-12528, -12529, -23918, -23919) and behind the Norshore's stage (-23930), and Gateway Centre Plaza (210205679, 2014);
  - come back, on the north side of Howard Street, which the old auditorium box had cleared: 1632-40 W. Howard (209957564,
    three storeys, built 1936), 7606-10 N. Marshfield (209958968, three storeys, 1936) and 1646-60 W. Howard (209957607), which
    the assessor dates 1967 but whose outline is roofed on the 1938-39 photograph (the photo survey's 0.92), so it should come
    back as a stand-in.

  Once rebuilt, no building of the scene stands within either model's plan (checked against every outline and stand-in near
  them). Marshfield Avenue south of Howard Street, along the Howard's east side in 1950, is a service way today and the scene
  draws no street there.

## The Broadway Armory (0.2.50)

The Broadway Armory, built in 1916 as the Chicago Arena ice rink, 5917 N. Broadway, until now a box under a pyramid, is
modelled as it stood in June 1950 by `src/armory.cpp` (`armory_model`; the kind `broadway_armory` in
`tools/build_skyline.py`). Its record in `data/prominent.json` now stands on the City's footprint and carries a `"model"`
block and a `"grounds"` box. Triangles close to and far off: 10,546 and 876. It stands on the east side of Broadway south of
Thorndale Avenue, its back to the 'L' embankment: the south end of Thorndale's platform faces its north end; the hall's east
wall is 48 m from the northbound track, the aisle's 42 m and the annex on the alley 22 m. From the trains it is a long brick wall of piers and
clerestory windows over the aisle, the annex and the yard; from Thorndale's platform the north block and the hall's north
gable; from Granville's platform, 450 m off, the gable over the shops along Thorndale Avenue.

Sources:
- Women and Leadership Archives, Loyola University Chicago, "A Community Dream: The Extended Evolution of Chicago's Broadway
  Armory Park" (11 April 2023): built by the Wood-Springer Company in 1916 as the Chicago Arena, "Chicago's great inland
  lake"; the rink "300 feet by 115 feet", $500,000 and six months to build; "balcony dining rooms 'as cozy as your
  library'"; leased to the War Department as an armory in October 1919, dedicated in February 1920; of the photograph of
  1920, "The building's opulent, glass-filled entrance, ornate ironwork, and appealing red brick does not resemble a
  foreboding fortress like many other armories of the era"; a new roof in the rehabilitation before the park opened on
  1 April 1985. Its photographs: the rink in 1917 and the "4th Reg. Armory" in 1920 (Chicago History Museum), the Broadway
  front with a fire engine (Edgewater Historical Society, about 1990), an aerial view from the north-west of 2011.
- The Chicago Park District's history of the park: "In 1916, architects Carpenter & Weldon designed the enormous Winter
  Garden Ice Skating Rink"; the State's armory by the end of the First World War; leased to the District in 1979, bought in
  1998; "five gymnasia and 13 rooms" (quoted on Forgotten Roller Rinks of the Past).
- Forgotten Roller Rinks of the Past, "202nd Armory Rink (aka Two-OH-Two)", after Tom Russo, Chicago Rink Rats: the
  Winter Garden opened in 1917, 115 by 300 ft; the National Guard's headquarters by 1928; "The World's Largest Roller
  Skating Rink" from 1937 until 1942, when the drill floor was wanted for the 202nd Battalion; the photographs of 1917 and
  1920, the roller rink on 12 March 1938 (looking along the hall: a gallery on one side, tall windows on the other, small
  windows high in the end wall), and the Broadway front in 2009 (Google Street View).
- Edgewater Historical Society, Broadway slide show: the front with the fire engine; Broadway looking south from Thorndale
  (1980s). chicago-l.org's Thorndale page: the views south from the platform of 2001 and 2012.
- The Cook County air photograph of 1938-39 (Illinois State Geological Survey, IL_Cook_1938_39, read at its native 0.5 m):
  the hall's dark roof crossed by sixteen stripes, a light roof along Broadway and over the north end, a light roof over
  the annex on the alley, trees in the yard south of it and a light roof at the yard's south end. Today's
  orthophotograph (Esri World Imagery) and OpenStreetMap way 192993421 (the City's footprint, 73 by 111 m) for the plan;
  the Cook County Assessor's parcels for the neighbours' years.

- *The frame*: u east and v south along Broadway's grid, 1.3 degrees off the route's; the record's point is the plan's
  centre (it moved 0.3 m). The footprint's walls lie within 0.5 m of the plan.
- *The head-house on Broadway*:
  - the entrance pavilion of cream stone, 11.0 m wide and 0.6 m proud of the fronts, its south edge where the range
    begins: two broad piers either side of a round arch of 5.4 m, the arch filled with glass over a screen of doors (its
    bars painted light, as in 1920), the fanlight's radiating bars; the archivolt and keystone, roundels in the spandrels,
    an impost band, the entablature and its cornice, an attic with a raised panel and its cap; on top the crest (a
    pedestal, an aedicule with a niche, a little dome and a finial, scrolls either side) and two flagpoles behind it, as in
    the photographs of 1920 and 2009;
  - the north block (14.2 m deep, 45.8 m across): on Broadway a bay of red brick north of the pavilion with a window on
    each floor (as in 1920 and 2009); its north face over the lot by Thorndale and its east face on the alley in browner
    brick with windows on two floors and a door; a stone coping;
  - the range along Broadway (5.4 m deep, 92 m from the pavilion to its south end): fifteen bays, each a round-headed
    window upstairs with its header course and keystone and a window below, or in every fourth bay a door with a stone
    surround; a granite plinth, the belt course under the upper sills, a corbel course and the cornice band, the parapet
    with its coping and two merlons to a bay; its lean-to roof rising behind the parapet to the hall's wall; its south end
    on the gap before 5857 N. Broadway.
- *The drill hall* (38.8 by 95.6 m, sixteen bays of 5.98 m): brick walls on piers that rise past the eaves with stone
  caps (as the photograph of 2011 shows them along the west side); on the west a strip of clerestory windows, two to a
  bay, over the range's roof; on the east tall steel-sashed windows over the aisle's roof under stone lintels, a string
  course under them, and north of the aisle windows below as well; the north end over the north block and the south end,
  each with a row of eight small windows under the eaves (the 1938 photograph's end wall) and a gable with a parapet and
  a stone coping on its rakes; the roof two low slopes of dark felt with the trusses' lines standing up as ribs, a ridge
  roll and ventilators on the ridge.
- *The 'L' side*: the aisle along the hall's east wall (6.4 m wide, from the annex's north wall to 3 m short of the hall's
  south wall), its lean-to roof dark with the hall's on the 1938 photograph, windows to the yard and a row of small ones
  over the annex's roof, a door on the alley; the annex (19.6 by 31.7 m, one storey) with a garage door on the alley's
  turn and windows on the alley and the yard; the shed at the yard's south end; the yard's brick wall on the alley with a
  gate, and on its south side; downspouts on the hall and the aisle.
- *After dark*: about a third of the head-house's windows and a fifth of the hall's clerestory light one by one; the lobby
  behind the arch and the two lanterns on the piers at dusk. Nothing is floodlit (none known).
- ESTIMATED from the photographs' proportions (storeys of the range against its windows and the pavilion's arch): the
  range's belt course 4.6 m, cornice band 9.3 m, parapet 10.3 m and merlons to 11.1 m; the north block's parapet 11.5 m;
  the pavilion's top 11.6 m, its crest to 15.9 m and the flagpoles to 18.4 m; the arch's springing 5.1 m and crown 7.8 m;
  the range's roof from 9.5 m at its front to 11.6 m at the hall; the hall's eaves 13.6 m and ridge 17.6 m (a rise of 4 m,
  the record had 18 m), the piers to 14.35 m; the aisle's walls 7.4 m and its roof from 7.0 to 8.0 m; the annex 5.3 m, the
  shed 4.5 m, the yard's wall 2.3 m; the windows' sizes; the shades of the brick and stone.
- ASSUMED: the roof's form in 1950 (today's of the 1980s is a low gable; the 1938 photograph shows sixteen dark stripes
  across it, drawn as ribs at the trusses' lines) and the ventilators; the clerestory windows' places outside (the
  photographs of 1917 and 1938 show them from within); the aisle's walls and windows; the annex's height and openings, the
  shed's form, the yard's walls and gate, the downspouts; the north block's windows and door (the photographs show its
  brick, not its windows clearly); fifteen bays on Broadway (counted 14 to 16), the doors in every fourth bay with their
  stone surrounds (as today's), the corbel course; the lanterns, the fan's light bars and the flagpoles as in 1920 and 2009;
  soot on the brick of 1950. No sign or lettering is drawn (the banner and marquee over the entrance in 1920 are not known
  for 1950); no flag.
- The record: placed on the plan's centre; its height 13.6 m to the eaves and its top 17.6 m (they were 18 m both); its
  plan 70.8 by 109.8 m; its ground tiers the head-house with the hall (46.7 by 110.7 m) and the 'L' side's buildings and
  yard (25.4 by 80.1 m; its east edge 1.4 m short of the annex's south-east corner, so that the box keeps the 7 m from the
  western track's centre that `tools/build_skyline.py` keeps, and the model is not moved); a tier of the roof to 17.6 m;
  its colours, sources and confidence (3, from 2). Its `"grounds"` box covers the head-house, the hall and the aisle.
- Scene buildings and trees, for the merge and the next build of the main line's scene: the new ground tiers lie within
  the old 73 by 111 m box, so nothing more is cleared. One building comes back: OpenStreetMap way 210390977, Thorndale
  Plaza, 1123-1129 W. Thorndale Avenue (one storey; the assessor's year 1913), which lay within the old box's reach at its
  north-east corner (the alley and this store, not the armory). Ways 210392143 (5857 N. Broadway, three storeys, 1908 by the
  assessor), 210392404 and 1509645547 (the garages behind it) stay out as before, their centres within the scene builder's
  6 m of the hall's tier; 5857 N. Broadway stood against the hall's south wall in 1950, so the gap there stays until the
  builder lets it in. The grounds box takes out eight of the trees the scene scatters over today's Broadway Armory Park
  (OpenStreetMap way 1509645561, the whole block from Thorndale Avenue) inside the head-house, the hall and the aisle (in
  today's scene they stand inside the walls, four of them through the roofs); the two in the yard stay. The lot between the
  north block and Thorndale Avenue keeps the park's lawn and paths of today; what stood there in 1950 is not known.

## The scene made again for the fifth batch of landmarks (0.2.50)

- The Wilson yard's ground (`data/wilson_yard_1950.json`) is laid as the other 1950 yards' (cinders, no trees, no undated
  buildings), and Sunnyside Avenue (way 185490144), which today runs on across it to the 'L', stops at its edge as in 1950.
- The photo survey's roofed ground on the truck lot west of the North Shore's tracks at Harrison Street, Milwaukee, is left
  out: the 1951 photograph shows parked trailers and autos there, not roofs.
- Both lines' scenes are made again for the new landmarks' grounds: the stand-ins inside the Norshore's wings and beside the
  Howard's auditorium go, and the buildings on the north side of Howard Street that the Howard's old auditorium box had cleared
  (ways 209957564, 209958968, 209957607) come back; Thorndale Plaza (way 210390977) comes back beside the Broadway Armory.
- The Wilson yard's tracks are on the main line only: the Evanston line keeps its own copy of the side tracks south of
  Howard, not yet made again with them.

## The walks before the Vic Theatre (0.2.51)

- The Vic's record (`data/prominent.json`) has grounds: Sheffield Avenue before the front, both its walks, 19 m east to west
  from the front to the shops opposite and 34 m north to south. The five trees the scene had scattered along those walks (three
  3 m before the doors, two on the far walk opposite) are gone, so the front is seen whole. The trees are taken out after all
  else is placed, so nothing else in the scene moves; no building stands in the box.

## The Nash plant's south-east block closed on the south (0.2.51)

- The south-east block of the Nash plant (the sawtooth shops from 56th Street to the C&NW's tracks) drew its south wall
  nowhere: the shops along 57th Street cover most of it, but from the North Shore's tracks to those shops (u 33 to 66 on the
  plant's plan) its south end stood open, and a northbound train looked into it. That stretch has its wall now, brick with
  windows like the rest, and so has the short stretch behind the office (u 200 to 220).
- The last of the shops south of 57th Street (66 to 120 by 380 to 405) had no west wall where the power house beside it ends
  (v 402 to 405); a strip of plain brick closes it.

## The browser's sound lightened (0.2.51)

- On a desktop browser every sound outside the cab (up to 24 at once: other trains, crossing bells, sirens, the churches)
  was placed by HRTF, the costly kind of panner: each convolves, and twice over while the way to its source changes, which
  for every source is every frame while the camera moves. Now only the four nearest are placed by HRTF and the rest by equal
  power (left and right), each switched as it comes near or goes away (a source keeps HRTF until it is past the six
  nearest, so none flickers between the two). Phones and tablets were and are placed by a stereo panner. `web/sound.js`.
- Each church in earshot had its own reverberation, a convolver of 5.2 s, and kept it six seconds after it was out of
  earshot. All the churches now send to one, through the stone's lowpass as before; its output is not placed but goes to the
  outside bus as it is (a nave's sound comes from all round), and a church's sends are cut when it goes, so none is left
  feeding it. With the reverberation no longer through the panner, the 2.6 dB made up for the HRTF panner's loss on it is
  dropped. `web/music.js`.

## The grounds of Loyola University and Mundelein College (0.2.52)

- **What it is.** The ground between the campus buildings, from the embankment of the 'L' to the lake and from the backs of
  the lots on Loyola Avenue to Sheridan Road, as it was about 1950: the lawns, the athletic field, the walks and drives, the
  tennis courts, the seawall and the beach before it, the trees, and the buildings of 1950 that today's map has not got. The
  data is `data/loyola_grounds_1950.json` (latitude and longitude, each item with a note and its sources); `tools/build_scene.py`
  lays it over the scene once everything else is placed, so nothing else in the scene moves. Within the grounds the trees and
  parking lots the scene had placed are taken out and the traced trees stand instead; the buildings the file names are dropped.
- **Traced from the Cook County air photograph of 1938-39** (the ISGS mosaic, read on crops turned to the world's axes at 0.5 m,
  and a top-hat filter of the same crops to bring out the walks, which show as thin bright lines): eighteen walks (among them
  the long walk west of the Northland Apartments from Sheridan Road to the tennis courts and on along the east side of the
  athletic field, the walk from Loyola Avenue down the open strip east of the row of flats there and across the north-east
  corner of the practice field, the walks east of Dumbach Hall and Cudahy Science Hall and across the quadrangle to the Jesuit
  residence, the straight walk before the residence's front, the walk before the library and the one along the lakefront inside
  the seawall), Piper Hall's drive past its west side to the carriage house and Philomena Hall's along its west side to its
  coach house, the athletic field's cinder track (fitted as two straights and two half circles to the oval on the photograph:
  about 163 by 79 m outside, its axis 11.8 degrees east of south) with the football field inside it (its yard lines are faint on
  the photograph) and the practice field north of it, the bleachers along the field's east side (a row of stands on the
  photograph), the tennis courts (the bright rectangle north of the Northland Apartments, 60 by 36 m), the seawall's line
  (straight from north of the library to the chapel, then curving south-east past Piper Hall to Sheridan Road), the lawn's
  extent, and the trees: 39 single trees where the photograph shows a crown and two groves (north of the library, east of the
  Jesuit residence), 68 in all. Shadows on the photograph fall to the north-north-west and are long; where a dark patch can be a
  building's shadow it is not taken for trees.
- **The stray buildings about the Skyscraper.** West of it the photograph shows one large building, not the cluster of small
  houses the photo survey had put there: the **Northland Apartments**, which Mundelein College bought in September 1963 for its
  students (Northland Hall) and Loyola demolished in 1992 (the Women and Leadership Archives' page on Northland Hall). A U round a
  court open to Sheridan Road, 57 by 73 m: its outline is traced from the photograph; the archives' photograph of 1963 shows five
  storeys of buff brick over a stone ground floor with Spanish Baroque terra cotta, an undated aerial view of West Sheridan Road
  the west block under a dark roof. It stands as a generic apartment building of five storeys in buff brick (its seed is picked
  for the colour). East of the Skyscraper stood **Philomena Hall**, a twelve-room brick American Foursquare with a coach house,
  Mundelein's first residence from 1934, razed in 1962 (the archives' page, photographs of the 1930s): the photograph shows its
  porch and front walk where the survey had four small stand-ins. North of Piper Hall stood **Piper Hall's carriage house**,
  taken down in 1961 for Coffey Hall (the archives' page on Coffey Hall); the photograph has a roof at the end of the drive. The
  three stand as generic houses of two storeys under hip roofs (dark red brick and red tile; the carriage house light, under a
  green roof). Seventeen stand-ins go with them (-23024 to -23028, -23035, -23160 to -23164 on the Northland Apartments;
  -23029 to -23032 east of the Skyscraper; -23157 and -23158 north of Piper Hall) and -23159, a garage on the junction of two
  walks at the south end of the athletic field.
- **Later buildings left out**, all undated in the table and kept by the photograph or the district rule: Coffey Hall (1961-62),
  the Crown Center for the Humanities (1984; Loyola's archives), the Alfie Norville Practice Facility (of the 2010s), and BVM
  Hall across Sheridan Road (begun in 1957 as the BVM Scholasticate, later Wright Hall; the archives' timeline), where two
  stand-in houses (-97004, -97005) stand on the roofs the photograph shows there. The parking lots the scene had laid beside
  them and on the campus go too (five).
- **Loyola Avenue.** Where Mertz Hall (1968) and the Norville facility stand today, on the south side of Loyola Avenue between
  the embankment and the walk into the campus, the photograph shows a row of eight flat roofs, each about 22 m deep and 8 to 16
  m wide with narrow gaps between them. Mertz Hall had left the lot empty and the Norville facility stood on the rest; the row
  now stands as stand-ins traced from the photograph (-97006 to -97013): five flats of two storeys and three apartment buildings
  of three, in brick, their kind and storeys taken from the dated buildings nearest (houses of two storeys and apartments of
  three, 1909-16) and ESTIMATED. Two stand-ins of the photo survey go: -23137, in a front yard where the photograph shows trees
  and shadow, and -19402, on the open strip the walk from Loyola Avenue runs down.
- **Other sources.** The Loyolan of 1940 (a sketch of the campus from the south, Loyola's archives): four tennis courts side by
  side inside a tall fence, floodlight poles along the field's east side, the walks about the long lawn. A photograph of a game
  at Loyola Field in 1926: low wooden bleachers along the east side. An aerial photograph of the campus of about the 1950s
  (Loyola's archives, shown by DNAinfo in 2014): tall poles at the field's edge. A photograph of Piper Hall's west side of about
  1938: the drive under the porte-cochere. The aerial photograph of Coffey Hall's construction, 1961: the concrete seawall and
  a pebble beach beyond it. Loyola's Jesuit heritage page on Dumbach Hall: the seawall there by 1908.
- **How it is drawn** (`src/world.cpp`, `grounds_feature`; road kinds 7 to 13, `src/scene.h`). The lawn is an area of the park
  kind and the fields of the playing-field kind (the ground's own colour, at the grid's 25 m). Walks (concrete, the streets'
  walks' colour) and drives (asphalt) are strips lying on the ground, their middle sampled every 2.5 m, 8 and 6.5 cm up; the
  track is the cinder track the schools' fields have. Paving comes from the tools as triangles already cut to the wide grid's
  own (25 m squares halved corner to corner), each lying in the plane of the ground under it: the courts' clay 5 cm up and their
  white lines 9 cm. The beach before the seawall is sand on the ground as the tiles draw it (a node under the lake is drawn
  below the water), so it runs down into the water where the bank does; a piece wholly under the water is left out. The seawall
  is a concrete face from its coping, 0.4 m over the lawn, down to the beach. The bleachers are eight rows of wooden seats 6 m
  deep and 3.2 m high; the floodlight poles 21 m steel masts with a frame of lamps turned to the field, not lit; the courts'
  fence a post every 3 m, a top rail and a light mesh, 3 m high, with a net across each court. About 4,950 triangles in all
  (walks 1,382, drives 142, track 216, paving 894 before the sand under the water is left out, bleachers 70, poles 192, fences
  and nets 1,336, seawall 714), loaded with the line's sections like the streets.
- **ESTIMATED or ASSUMED:** the Northland Apartments' height (five storeys, 17 m to the parapet) and its year (not found; the
  1920s by its style), the walk down its court; Philomena Hall's size (13 by 13 m) and the coach houses' sizes and storeys; the
  walks' widths; the track's width (7 m); the bleachers' height and rows; the floodlight poles' places, height and form; the
  courts' surface (clay) and the fence's height; the walk before the Skyscraper's doors (6 m); every tree's height and the groves'
  spacing; the beach's width (35 m out from the wall, the water's edge where the elevation data's grid puts it). The walk to
  Piper Hall's terrace leads to the steps of the model, some 7 m west of the walk on the photograph.
- **Left out:** lamp posts along the campus walks, benches, a flagpole and statues (no photograph found shows any on the
  grounds); the flower beds and hedges the undated aerial view and the 1940 sketch show (their places can not be read off the
  photograph); the field's fence; the parking by the lake and Mundelein's drive to it; Piper Hall's porte-cochere (a matter for
  its model).
- **The Evanston line** takes the campus's walks, buildings, trees and lots from the main line's scene (south of Howard Street
  its own scene has none), but keeps its own copy of the areas: the lawn's and the fields' colours will show on it when its
  scene is made again.
- **Checks.** Scene diff against the base: 24 buildings dropped and 14 added, 2 trees out and 68 in, 5 parking lots out, 3 areas
  and 47 pieces of ground and fixtures added, all within the grounds, across Sheridan Road from them and along Loyola Avenue;
  nothing else in either list moved (108,282 buildings before, 108,272 now). Quick tests 242,314 checks, 0 failed. Wilson to
  Howard driven both ways (`./build/test segment 14 15`): 69,895 checks, 32 failed, every one the bridge-clearance check at the
  same places as before.

## Sirens, crossing bells and North Shore trains heard from the free camera (0.2.53)

- The sound list (`src/sound.cpp`) looked for the sources it finds by their place on the line (the North Shore's trains,
  the crossings' bells, the sirens of the street traffic) about the driven train's place; with the free camera out the
  train stands parked far off the map, so none of them was ever heard from it, though the traffic and the trains were
  there. It looks about the camera's place on the line now, as the traffic and the scenery already did. Over eight minutes
  at Belmont at 5 p.m. the free camera hears sirens for 141 source-seconds, the train standing there 139.

## The LaSalle-Wacker Building's floodlighting carried up its shaft (0.2.53)

- The floodlights on the wings' roofs lit only five storeys of the tower above them, brightly, and the crown was lit by its
  own; the eleven storeys between stood dark, a black band across a floodlit tower that no photograph shows. They light the
  shaft all the way up to the crown's now, fading as they go to some half at its top (`src/lasalle_towers.cpp`: a band may
  say how bright its top is against its foot). No floodlit face is let go darker than the page's floodlight rule allows
  (its brightest channel 0.25), or it would glow as a lamp-lit room's. The floodlighting itself stays as assumed for 1950:
  "upward floodlighting" when the building was new, its use in 1950 not verified.

## Feeders on the catenary bridges beside a power line (0.2.54)

- A catenary bridge had crossarms for the feeders only where no power line ran within 45 m of the track; beside one it was
  left plain, as if the feeders rode on that line. So from 19.0 to 20.5 mi and from 20.7 mi on (the Niles Center branch,
  where a tower line runs 10 to 37 m off the track) the wire had no feeders over it, but for a short stretch where the
  line swings away. Now every bridge has them unless the high-tension line's own towers carry the wire (as along most of
  the Skokie Valley Route, where the feeders are the towers'); the same for the bridges on the side tracks at South Upton.
  `src/world.cpp`.

## A phone's menu of its own (0.2.55)

- On a phone the menu was laid out as a tablet's, at least 1040 by 560, and scaled down to the screen: on a large iPhone held
  on its side to 0.68, its type at two thirds of its size (14 px at about 9.5), the column of trains' buttons running into
  the timetable's and the Start button kept at the panel's foot covering the date and time. A phone's menu is drawn at least
  780 by 420 now (scaled to 0.90 on that iPhone, 0.95 upright, 0.73 on the smallest), with type of 16 px, a narrower column
  of trains (their names without the lines under them; Settings, About and full screen as icons), From and To side by side
  as Date and Time are, the timetable's list shorter (a tap opens it whole) and the route's description left to the map's
  foot: on a large iPhone the route, the timetable, the stations, the date and the time all show above the Start button.
  Tablets and desktops are as they were. `web/index.html` (body.phone), `web/electroliner.js` (layout).

## Sound on phones (0.2.56)

- A browser lets a page's sound begin only on the user's own act. The page began it on a key or on a pointer coming down,
  and on a touch screen a finger coming down is not such an act (its lifting is), so a phone or tablet never had sound. It
  is begun on a finger's lifting and on a click too now, and an iPhone is asked to play it as media plays (its silent
  switch would otherwise mute it). `web/electroliner.js`.

## The screen kept awake (0.2.57)

- The page asks for the Screen Wake Lock on the user's first act and again whenever it comes back into view, so a phone
  or computer does not dim or lock its screen during a run, as with a video playing. Browsers without it are as before.
  `web/electroliner.js`.

## The High-vis HUD a quarter larger on phones and tablets (0.2.58)

- It was scaled to 0.6 at most on a phone and 0.8 on a tablet; now 0.75 and 1, still fitted to stand clear above the pad's
  buttons (6 px over the highest of them, where it was 16), so at its fullest (time, next stop, signal, speed restriction)
  it reaches down to them. `web/electroliner.js`, `web/index.html`.

## One world, stage 1: the side tracks and the CTA's courses held once (0.2.61)

Until 0.2.60 each line was made by running the tools once for it: the Evanston line had its own whole list of side tracks
and its own set of CTA courses, which held the 'L' from the South Side to Howard a second time and had drifted from the
main line's (Wilson yard was in one and not the other; beyond Howard 2,087 points lay in the same places in both and only
624 agreed in height and kind), and the junction at Howard Street was drawn two ways.

- **One list of side tracks.** `tools/build_branches.py` is run once and judges every track of the map against both
  lines at once (the main line from end to end; the Evanston line from the station where it stops being the main line's
  own track, 26,900 m): what lies in either line's bed along it is that line's own track, a track that leaves either
  starts on it at its rail height, a track beside either stands at its level, and so on, each rule written once for a
  line `F`. It writes `src/gen/branches.cpp`: every point with the section that draws it on the main line, and beside
  the list `BRANCH_SEC_EVANSTON`, its section on the Evanston line; -1000 where a point is no side track of a line (out
  of its reach of 1,500 m, or the line's own track). A length that only one line reaches for part of its way is written
  in pieces that meet end to end. The engine reads the section through `rail_sec()` (`src/scene.h`, `src/line.cpp`) and
  passes over what is not on the driven line's list; nothing is copied when a line is chosen. With the second line
  switched off (`NO_EV=1`) the tool still writes the main line's old list point for point (72,566 rows), which is how
  the rewriting was checked; with it on, the main line's list differs from the old one only in sections 134 to 137
  (the junction) and the Evanston line's only there, at Wilson yard (now on both lines) and north of Linden, where the
  old list had a track that was never there: the main line's rule for the Chicago & North Western's Skokie branch,
  applied to the wrong line, had laid a third track beside the North Western's real pair for 1.4 km.
- **Howard Street junction, laid once.** Beyond 26,900 m each line's own tracks are also the other line's side tracks,
  laid on the lines' own geometry (flags 524288, the main line's own; 1048576, the Evanston line's): on the main line
  the Evanston pair, its northbound track leaving ours and its southbound coming off the west platform track and across
  the inner platform track and our own on the level; on the Evanston line the Skokie Valley pair and the two inner
  platform tracks that run on into it. Each stands at its own line's rail heights. The map's copies of the Evanston
  tracks, which the main line had before, tied into the yard's leads, are gone from it. The junction's layout is the
  model's own (ASSUMED: no track plan of Howard in 1950 was consulted; the real junction may have had a flyover).
- **The junction at one level.** The Evanston line's rails are the main line's for 100 m beyond the place the lines part
  (to 27,000 m, by where its southbound track has crossed ours), easing to its own over the next 100 m; they eased from
  26,900 m before, and the two lines' rails stood half a metre apart where their tracks cross. No grade is over 1.8 per
  cent. Its own track table no longer runs two of Howard's platform tracks on as 30 m stubs, nor jumps its 'track
  beside ours' from the inner platform track to the southbound in one station. `tools/build_line.py`.
- **One set of CTA courses.** `tools/build_cta_paths.py` finds them once, over the main line to Howard and the Evanston
  line on to Linden (the whole of the CTA's North Side) with the one list of side tracks, and writes
  `src/gen/cta_paths.cpp`. A point on the Evanston line's own track beyond the junction is track 5 (northbound) or 6
  (southbound): one of the driven line's own tracks when that line is driven, none on the main line (`cta_col`,
  `src/cta.cpp`). So on the main line too the Evanston Express and the shuttle now start from Linden; they came on at
  Main Street before, off the edge of what was drawn. The eight other courses are as they were to the point; the two
  Evanston courses moved only in height through the junction (up to 0.65 m, the level above).
- Not yet shared (the next stages): the scene (roads, buildings, trees are still made for each line), the North Shore's
  timetable trains on the Evanston line, and the ground cut for the other line's own track, which is a side track's (a
  graded cut, not the driven line's own with its portal).

## A fill between walls that ends at a steel span has its abutment (0.2.61)

Seen on the North Shore route just north of Howard, where the Evanston line's tracks and the yard's leads cross our cut on
steel spans (s = 27,210 to 27,335): each track's fill beside the cut is drawn between two concrete walls, and where the
fill ended at the span nothing closed it, so from our track the span's end hung in the air and one looked into an open
box. A side track's walled fill (flag 1024) whose next or last piece is steel now has a face across its end, from wall
to wall, from the formation down to the ground as it lies under each corner and under the middle (the cut's bank falls
away across it), lit as the other abutments are. `src/world.cpp`, in the side tracks' walls. Two bridges, four fill
ends. The bridge abutments are being redesigned as a whole (a helper's task); this is the one case that could not wait
for it, and that work should take it over.
make check: 242,301 checks, 0 failed; segment 14 16 on both lines: the known bridge clearances only.

## Ballast by whose track it is (0.2.61)

- The colour of a track's ballast went by the line driven: pale gravel on the main line north of Howard, gray everywhere
  else. So Howard yard and the Skokie Valley's tracks were tan from a North Shore train and gray from the Evanston
  Express. It goes by the track now (`ballast_own`, `ballast_rail` in `src/world.cpp`), from dated colour slides of
  1951-63 looked at for the purpose (Trolley Dodger and chicago-l.org; colours read by eye, film casts allowed for):
  the Skokie Valley pale cream-buff gravel (Dempster 1940s, Glenview 1958, Northbrook 1960, Lake Bluff 1962; "stone
  ballast" in Railway Signaling, June 1938), but dark in the cut from Howard to about Asbury Avenue (1956-62; where it
  turns pale is not known and is ASSUMED to be over the kilometre beyond Asbury); the 'L''s embankment from Wilson to
  Howard pale cream-gray gravel (1951-63), where gray was drawn; the Evanston line browner (1960-63), brown earth at
  ground level by Isabella; Howard yard mid-gray (one photograph of 1954: weak) and so every yard of the 'L'; the
  Harrison Street yard black cinders (1955, 1960); other railroads' tracks the gray drawn before (not looked into).
  The stain between the rails is rusty brown, where a thin wash of near black was drawn. No written specification of
  the 'L''s ballast was found.

## The substations' own structures are not transmission towers; the two yards beside the line as in 1950 (0.2.61)

- **What was wrong.** The high-tension lines are taken from today's map, a tower at every node of a `power=line` way. Round
  a substation the map draws the yard's own work as lines too (the taps from a tower line into the yard, ties, bus
  connections), so every pole frame, portal and transformer those short ways run to stood in the scene as a 30 m lattice
  tower with wires to the next: 13 of them at the yard by the North Side Sewage Treatment Works (18.9 mi) and 21 at the two
  yards at Church Street (22.4 mi), some with their wires ending in the air. The map's own tags say what they are
  (of the 34: 14 `tower`, 8 `portal`, 5 `pole`, 4 `transformer`, 3 untagged; the tags are not in the files the
  builder reads, which hold ways only), and the Cook County orthophotograph of 2018 (Illinois State Geological Survey, 15 cm)
  shows it: at the first yard four lattice towers stand on the lines along the track and everything else is a frame of
  two or three poles or a portal in the bus work; six of the ten nodes tagged `tower` there are pole frames.
- **The rule** (`tools/power_yards.py`, called by the scene builder when its other lists are made, so that nothing else in
  the scene moves):
  1. A way under 600 m long with a node inside a drawn substation's fence or within 60 m of it is the yard's own work
     (the longest such tap is 400 m; the shortest real line way at a drawn yard 1.2 km). A node that lies only on such
     ways, itself inside the fence or within 60 m of it, is no tower and is left out.
  2. A line's end node standing inside a fence is the line's take-off structure: it becomes a gantry (flag 4), set at
     least 12 m inside the fence, and the last tower's conductors come down to it.
  3. Any other line whose last tower stands within 150 m of a fence gets a gantry inside the fence opposite that tower;
     a yard no line ends at is tapped from the nearest tower of a line passing within 150 m.
  4. A tower left with no span at all is left out.
  At the 12 yards: 38 nodes left out, 12 gantries (4 of them the map's own end nodes); 921 towers were 951. Beside the
  track: Niles Center 13 out, 2 gantries; Church Street 21 out; Elmwood (24.65 mi) a gantry tapped from the tower in the
  yard; Kenosha (62.0 mi) the line's end node a gantry. Away from it: Evanston, Saint Rita and Branch the same; Devon
  3 out, a gantry; North Chicago and the yard at 65.8 mi a gantry each; Oak Creek 1 out, 2 gantries. The towers of the
  catenary strip (flag 1) are untouched, and no tower more than 60 m from a drawn yard's fence is. The regenerated scene
  differs from the one before in its towers, its yards and their outline points only; the Evanston line's scene has
  neither towers nor yards and is unchanged.
- **A gantry** (`yard_gantry` in `src/world.cpp`): three lattice columns 11 m apart with a lattice girder across them,
  its top 13.7 m up, a peak over each column; one bay for each circuit of the tower line, the three conductors of a
  circuit made off on strain insulators 3.35 m apart and jumpered down to post insulators on a switch beam at 7.6 m.
  The pattern is that of the outdoor stations of the 1920s to the 1950s; every size is ESTIMATED from the practice of the
  time for 132 kV (bays of 30 to 36 ft, phases 10 to 12 ft apart, the girder 40 to 50 ft up), none measured here. 878
  triangles near (744 of them the open lattice), 198 far; a tower is 608 and 320. A line's last tower turns its arms to
  halve the angle to its gantry, as an angle tower's stand, so that no conductor runs through the tower. The yards' own
  frames, transformers and switches keep 5 m and more clear of a gantry.
- **The yard by the sewage works (18.86 mi)** is the Public Service Company of Northern Illinois's Niles Center
  substation (No. 85; today ComEd's Skokie-Oakton Street, TSS 85), the terminal of the company's first 132,000 volt
  line: "a 132,000 volt steel tower transmission line from Waukegan to Evanston, a distance of 27 miles", completed in
  1923 (Investment News, 27 December 1924); "Waukegan-Niles Center, 27.5 miles" in the table of 132 kV lines in the Journal
  of the A.I.E.E., January 1928, which adds a second line, Waukegan to Northwest Station, with "six mi. of 132-kv.
  underground line connecting the Northwest Station in Chicago with the overhead transmission line from Waukegan at the
  city limits", in service since June 1927 (the city limit is Howard Street, 400 m south of the yard, six miles from
  Northwest Station). The Tribune names "the Niles Center substation of the Public Service Company" on 2 November 1928
  and 25 March 1930. It stood in 1950, smaller than today: the 1938-39 air photograph shows a tract bounded on the west
  by the edge of a fenced rectangle of bare ground (56 by 77 m), with dark structures east of it where today's lattice
  bus structure stands, and open field where today's western 170 m lies (the house there first appears in the 1972
  revision of the USGS sheet; in 1958 the place was rebuilt as "New Skokie Substation 85", Electrical World, 14 July
  1958). Drawn on that tract, 152 by 80 m (`outline_1950` in `data/power_yards_1950.json`; ESTIMATED from the
  photograph, as is everything in it: what the 1938 structures were cannot be read at 0.6 m to the pixel). Two lines end
  on gantries in it: the tower line along the track from the west, and the line along the canal from Evanston. The pole
  frames go; of the five lattice towers there today four stay.
- **The two yards at Church Street (22.4 mi)** are ComEd's Skokie Substation 88; the one is taken not to have stood in
  1950 and the other did not: neither is drawn, and the line east of the track runs straight through on today's towers
  nearest the place (ASSUMED; they were probably set again when the yard was built). The ground is open on the 1938-39 photograph (a lumber yard west of the tracks,
  a row of sheds east). The 138 kV yard east of the track is first on record in Electrical World of 14 July 1958 as
  "Skokie Substation 88", by then the place where the three lines from Waukegan end, with a 175 ft microwave tower; the
  article gives the year's work as the "planned expansion this year of three 138-kv lines to six", and the USGS sheet of
  1963 marks "Substa" and "Radio Tower" there on a fenced plot of about 65 by 115 m. The sheet of 1953 shows only the
  sheds, but it marks no substation at Niles Center either, so its silence proves little: that the yard was built
  with the lines' rearrangement of 1957-58 is the likeliest reading, not a record, and it is ASSUMED not there in 1950.
  The 345 kV yard west of the track is of 1974-75 (PJM, ComEd supplemental projects, 5 August 2025: its autotransformer
  "was installed in 1975", the breaker in 1974; no yard on the USGS sheet's 1972 revision). Today's buildings and trees
  inside the two outlines stay out, as before. To have the yards back as today's, with gantries in place of the towers,
  set `in_1950` true for them and take out `drop`, `keep` and `link`.
- **Three lines in 1938.** Railway Signaling, June 1938 ("North Shore Installs Automatics"): "The right-of-way is jointly
  owned with the Public Service Company of Northern Illinois for a considerable distance and three 132,000-volt,
  three-phase transmission lines parallel the North Shore tracks"; Electrical World, 1958, has them still three 138 kV
  lines until that year.
- **Left as it was.** The other yards on today's outlines and the lines to them (ASSUMED to have stood in 1950, as
  before). Elmwood is open ground on the 1938 photograph and on the USGS sheets of 1953 and 1963 has no more than a
  building or two: probably later than 1950, not established. Oak Creek Station's yard (79.0 mi, 3.2 km off) belongs
  to the power plant of 1953 and should go with its two lines when that is taken up. Today's second tower line on the
  north side of the track between 18.8 and 20.6 mi, which ends at the Niles Center yard on a lattice tower and may be
  the line of 1923 itself, is still not drawn (0.2.44 takes a line within 15 m of the track for one standing on the old
  roadbed, and the builder's tracks leave little room there); its last tower, left alone, is out. The yards' own
  equipment is the generic layout of 0.2.44. A yard's gravel still stops at 240 by 180 m where the outline is larger
  (Devon, Oak Creek).
- **Also found:** the Public Service Company and the Milwaukee Electric Railway & Light Company joined Waukegan and
  Kenosha with a 132,000 volt line in 1927 (Electrical World, 27 November 1926; "Waukegan-Kenosha, 20.7 miles" in the
  A.I.E.E. table), which bears on 0.2.36's finding that nothing records a line north of Waukegan. Its route is not known.
- **Checked** with renders from the cab both ways, from above and close to, before and after, at the two places, and one
  of every yard; the scene of both lines rebuilt.

## Milwaukee: the right-of-way from 5th Street to 6th Street re-laid; its two intersections and the alley as paved crossings (0.2.61)

Asked: 92.25 to 92.42 mi, "revisit these curves and crossings", each crossing "a single road surface with the tracks
cutting through it and the roads connecting to the edges of it at a flat level", as the level crossings and the street
the track lies in are made elsewhere.

- **What was wrong.** The street the track lies in stopped 55 m short of the cross street where the tracks leave it;
  from there to 70 m up 6th Street the two tracks ran on ballast, and the streets of today's map were laid over and
  across them as ordinary roads: South Baraga Street, which is the old right-of-way itself made a street after 1963,
  the bend of today's 5th Street into it, a slip road off Scott Street, and both carriageways' worth of 6th Street.
  5th Street north of Madison Street was missing (today it is gone). And the line itself was mislaid: it had been
  read off the 1951 county photograph before that photograph's tiles were placed truly (see "The 1951 Milwaukee air
  photograph: tile registration"), lay 6 to 9 m south-west of the tracks on curves of some 50 m radius, left 5th
  Street half a block early and wandered 3 m west in 6th Street beyond Scott Street.
- **What was there** (Milwaukee County's air photographs of 1951 and 1956, lio.milwaukeecountywi.gov, the image
  services aerial_1951 and aerial_1956, asked for at 0.2 m to the pixel over the two blocks; the 1937 one shows the
  same). The cross streets are Madison Street (where the tracks leave 5th Street) and Scott Street (where they come
  into 6th): Greenfield Avenue is a block south of Madison Street, and the tracks stay in 5th Street past it. The two
  tracks run up the middle of 5th Street, begin to curve left 30 m south of Madison Street's middle, cross that
  intersection inside 5th Street's roadway, and leave it over the west kerb and sidewalk in the 25 m north of Madison
  Street. Then open track on a private right-of-way across the block (a parking lot west of it in the south half, a
  vacant lot in the north half, houses close on the north-east), 23 m of it straight at 56.5 degrees west of north,
  with an alley 4.6 m wide across the tracks midway. They come onto Scott Street's paving over its south sidewalk just
  east of 6th Street, cross Scott Street's roadway on the slant and are straight in the middle of 6th Street 50 m
  north of Scott Street's middle; the corner north-east of 6th and Scott Streets has no sidewalk for some 15 m, where
  the northbound track passes. 5th and 6th Streets run straight on beside (north of Madison Street, south of Scott
  Street) as plain streets.
- **The line** (`tools/build_route.py`, after the line is otherwise finished). The middle of the double track was
  measured at thirteen places along the diagonal on both photographs (the photograph straightened along a first guess
  at the line, the tracks' pattern matched across it every 10 m; the two years agree to about a metre, and the street
  lines of today's map to the same). Fitted: two equal curves of 91 m radius with 23.2 m of straight between
  (ESTIMATED: 300 ft, 91.44 m, fits to 0.23 m r.m.s.; 250 or 350 ft to 0.9 m), on 5th Street's and 6th Street's own
  lines. ASSUMED: easements 20 m long at each end of each curve. As everywhere in these streets our (northbound)
  track is laid on the middle line and the southbound 3.96 m to its left (ESTIMATED from the 1951 photograph: the real
  tracks stood about 3.3 m apart, so the pair is drawn some 2 m west of its place, as in the streets either side).
  The line is replaced from station to station (148,380 to 148,920 m, Greenfield Avenue to 260 m north of Scott
  Street) without changing their number, so nothing north of it moves along the line: it is 1.46 m shorter, and its
  108 stations there stand 4.9865 m apart, not 5 (a quarter of one per cent). 107 stations moved, by up to 6.75 m;
  the rail's height, evened out over 80 m, changed by up to 0.28 m between 148,150 and 149,225 m; the tracks' table
  and every other distance are as they were. The seven points of the diagonal in
  `data/raw/extension_stateline_milwaukee.csv` are left as they are (moving them would shift every station beyond).
- **The scene** (`tools/build_scene.py`). The scene places trees, grave markers and parking by one stream of random
  numbers and judges many things by their distance from the line, so a line moved 7 m would have reshuffled trees
  from here to the end of the scene. It is therefore still placed about the line as it lay
  (`data/mke_diagonal_placement.json`: the 109 old stations), and the two blocks are put right at the end, inside a
  box (x -20,300 to -20,130, z -111,080 to -110,790): 9 street pieces out (Baraga Street, the slip road, the bend of
  5th Street, 6th Street's and Scott Street's old pieces) and 8 in (5th Street Greenfield Avenue to Scott Street and
  straight on beyond it, Scott Street 6th to 5th at 13 m, 6th Street as one roadway on the line of the stretch the
  track lies in); the intersection recorded at Madison and Baraga Streets is 5th Street's with Madison Street (stop
  signs on Madison Street, as before); 5th Street's traffic runs straight on to Scott Street; 11 stand-in houses that
  stood on 5th Street's line or the alley, and 33 trees on the tracks, the roadways or along the streets that are
  gone, are taken out. Compared record by record with the scene before: nothing else differs, and the order of what
  remains is unchanged. (If the line is ever changed south of here so that its stations no longer stand where those
  109 did, the tool says so, places the scene about the line as it lies, and still puts the two blocks right.) ASSUMED: 5th Street north of Madison Street brick like the part south of it (a street piece's
  flag 8, `ROAD_BRICK`).
- **The street the track lies in** now runs to where the curve begins (2,239 m beyond Harrison Avenue; it was 2,215)
  and from where it ends (2,484 m; it was 2,500), `STREET_RUNS` in `src/world.cpp`; the street itself running on from
  such a stretch's end is no longer taken for a cross street (it left the last 9 m without kerbs).
- **The three paved places** (`pave_init`, `build_paved_places`). Each is made as a level crossing is: the track runs
  through on its ballast, and the paving is laid at the rails' level (1.5 cm under their tops, as in the streets
  either side), cut open along every rail for its head, with the flangeway's floor dark 4.5 cm down, so that it can
  end across the tracks on any line. A place is flat pieces with convex outlines: at 5th and Madison the brick
  roadway straight on from the street's end and 27 m beyond Madison Street, its walks, and the west walk north of
  Madison Street which the tracks cross; the alley, on the ground and rising to the rails over 12 m; at 6th and Scott
  6th Street's roadway (asphalt, the tracks' concrete strip following them round), Scott Street's east of it, the
  corner cut back, and the walks, Scott Street's south walk crossed by the tracks. A walk stands a kerb's height up
  and drops to the roadway within 2.9 m of a track; the paving's edges go 42 cm into the ground. The streets that
  come in are ordinary streets: each is cut off half a metre inside the roadway's edge and brought to the level of
  its mouth, 1.2 cm over the paving, over 22 m; and because the rails fall along the line, so that the paving's own
  level varies by a few centimetres across a mouth, the paving is at the mouth's one level for 2 m in from it (not
  within 3.4 m of a track). The ground is cut down under the pieces as under a street.
- **Rails on the curves** are laid in steps of 1.25 m between the two streets (5 m steps turned 3 degrees at each joint
  and stood 3 cm off the curve between, half out of the paving's slot).
- **Overhead.** The line's poles stand 3.6 m out from the outer tracks, set farther out a metre at a time while that
  is in a roadway, the alley or the mouth of a street (so at the two intersections they stand on the walks and
  corners, the span wires longer); a support is moved along the line only where no clear ground is found within
  18 m. Spans on the curves are 11.5 m, 16.5 m over Madison Street, 14.5 m over Scott Street.
- **Checks.** Quick tests 242,314/0. Greenfield Avenue to National Avenue both ways 16,776/0; Mitchell Street to
  Greenfield Avenue 14,600/0. `CARSNEAR=hour,seconds,s0,s1[,out]` (`build/shot`) lists every road vehicle seen beside
  a stretch: in 5 minutes at 10 a.m. 115 passed, on the paved places 1.5 cm under the rails' tops (the paving's own
  level), none standing on a track. `ROADDUMP=s0,s1[,out]` lists the scene's streets, traffic, intersections and crossings there.
- **NOT DONE.** South Polcyn Street (the other diagonal of the freeway years, 60 to 110 m east of 5th Street) and
  the stand-in houses set along it and along Baraga Street's line still stand as today's map has them; the parking
  lot and the hedge or fence the photographs show along the south-west side of the right-of-way, and any crossing
  sign at the alley, are not drawn; cars on 5th and 6th Streets still do not wait for a train where the tracks swing
  across their lane; the real track centres (about 3.3 m) are not used.

## Tower 18, the junction at Lake and Wells Streets, laid as it was in 1950 (0.2.61)

The owner, of the 'L' junction at 6.4 mi: "right going smoothly to right, left going smoothly to left, straight going
dead straight through, all uniform track types. Clean this completely up." The junction was re-drawn from nothing.

**What was wrong.**
- It was today's map's junction, which is the one built in 1969: both Lake Street tracks straight through, and
  double-track curves in three of the four corners, every one of them the map's few nodes smoothed. That junction did
  not exist in 1950 (`docs/CTA_ROUTES_1950.md`, "(b) Junctions"), and a dozen pieces of track, each with its own deck,
  ties and rails, lay through one another in it.
- Our own curve had no one radius: by station 116, 74, 52, 39, 32, 28, 28, 29, 34, 42, 57 and 85 m. The track beside
  ours went round with it between 3.70 and 4.18 m off.
- Nothing was at one level. Our track began to climb to the Wells Street bridge 60 m before the curve and rose half a
  metre round it; the southbound line was one even grade from Tower 12 and stood 0.7 m above the Lake Street tracks it
  crossed; the side tracks stood anywhere between 187.27 and 187.96 m.
- Every side track's ties in the whole model (not only here) were wound upside down: their tops faced down, were
  never lit, and showed near black beside the brown ties of the route's own tracks. That is what made the junction's
  tracks look like different kinds of track.
- Where two tracks crossed, both laid their ties through each other. The route's own curve was drawn in 5 m chords (a
  ten degree corner at every station of a 30 m curve) while its ties were set on the true curve. The route's bents
  stood every 50 ft along our track whatever was beside it, so columns came up through other tracks' decks.

**The layout of 1913 to 1969**, which is what is laid (chicago-l.org, Tower 18: the text, and its track map of the
junction "between the 1913 and 1969 service revisions"; both Loop tracks ran counter-clockwise):
- the Wells Street southbound track (the Outer Loop; the North Shore's southbound line) dead straight through;
- our own track, the only way north: one curve to the right out of the Outer track in Lake Street;
- the Inner Loop's curve from Lake Street left into Wells Street, and outside it the "Outer-Loop-around" curve from
  the Outer track to the Outer track (in place until 6 September 1961; no regular trains in 1950);
- the Lake Street trains' way in: the eastbound Lake Street track curves right, across the Wells Street Outer track,
  onto the Inner; beyond that switch the eastbound track is a dead end, with a bumping post;
- the Lake Street trains' way out: off the Inner track in Lake Street by a reverse curve, across the
  Outer-Loop-around curve and the straight Wells Street track, onto the westbound Lake Street track, which lies on
  the line of our own;
- the tower, which stood inside the junction, where the eastbound track was carried through in 1969.
There was no track from the north leg to the west, and neither Lake Street track ran straight through.

**How it is set out.** `tools/build_route.py` lays our own track and gives the measures; `tools/tower18.py` (new,
called by `tools/build_branches.py` after every other rule) takes out whatever side track lay in the junction and
lays the rest; every track is an exact straight or an exact circular curve.
- Our curve is one arc of 35.73 m radius (117 ft) turning 89.17 degrees, from s = 10,286.4 to 10,341.9, tangent to
  the Lake Street and Wells Street straights. The real curve was of 90 ft (27.4 m). ESTIMATED radius: it is the one
  that keeps the line's length. A 90 ft curve between the same two straights is 3.5 m longer, and every place north
  of here would move by that. The length kept is the one the tools measure, from station to station in straight
  lines: a first try that kept the true length along the arc was 4 cm out by that measure, and 4 cm was enough to
  shift the North Shore's branch platforms 80 km away by up to 3 m (`tools/nsl_branches.py` finds places by distance
  along the stations). Stations 10,250 to 10,380 are set out again, 5.0016 m apart along the curve, moved by up to
  0.62 m; the count of stations (30,134) and every station outside those is as it was.
- All the curves leave Lake Street at one station (square across from where ours begins) and reach Wells Street at
  one: the Inner Loop's curve 34.50 m, the Outer-Loop-around curve 38.45 m (concentric to within the 0.05 m by which
  the tracks' spacings in the two streets differ), turning 90.9 degrees; the Lake Street trains' curve in 35.61 m,
  turning 89.1 degrees; their way out a reverse curve of 45.7 m (150 ft, ASSUMED) turning 16.8 degrees each way over
  26.4 m; the dead end 14 m (ASSUMED).
- The Inner track in Lake Street is held 3.90 m from ours for the last 90 m and ends where our curve begins. Through
  the curve our track is single (the route's third column absent, `sb` 0, from s = 10,290 to 10,340). North of it the
  track beside ours is the southbound line carried straight on (3.897 m off at s = 10,345, eased to the 3.93 m it
  keeps over the river). The southbound line still runs from s = 8,680 to 10,360 and its points are where they were.
- The two Lake Street tracks from the west are brought onto the lines of the Loop's two over their last 70 m (by
  0.36 m and 0.20 m), so the westbound one is dead straight with our own across the junction.
- One level: 187.219 m, the Loop's level in Lake Street, from s = 10,115 to the end of our curve at 10,345, and for
  every track in the junction. The rise to the Wells Street bridge begins beyond the curve and is back on the old
  profile 100 m on (16.9 per mille at its steepest; the rails are still 5.6 m over the raised street by the river).
  The southbound line is level with the Loop from Tower 12 to here: its rails in Wells Street and Van Buren Street
  are lower than they were by up to 0.76 m (at the junction; nothing at Tower 12), and the 15 side tracks that take
  their height from it (in Wells Street and Van Buren Street, and the curves at Tower 12) by up to 0.65 m with it.
- Structure (`src/gen/junctions.cpp`, new, written by `tools/build_branches.py`): 16 bents set out by hand under the
  junction, their columns in the two streets' own rows of columns or outside them, four at the corners of the crossing
  with a girder along each side; 136 pieces of the deck's own steel between tracks that part or meet less than a
  deck's width apart. The route's own bents are left out from s = 10,290 to 10,345, and the side tracks' own inside
  the junction. ASSUMED: every column's place (no plan of the steelwork was found).
- The tower: two storeys, frame, hipped roof with a stove's chimney, windows all round the upper floor, a door at
  track level, an outside stair (the text; photographs of about 1900, the 1930s, the early 1950s and 1964). ESTIMATED
  from the photographs: 3.4 m by 4.6 m, 5.3 m to the eaves, the stair on the east. ASSUMED: green walls and cream
  trim (a colour photograph of 1964). It is not lit at night.

**Drawing (`src/world.cpp`), for every junction, not only this one.**
- Side tracks' ties are wound the right way up: they are the route's brown everywhere now. This changes the look of
  every side track in the model (yards, sidings, the 'L's other lines), for the better.
- At a crossing the senior track's ties run through and the other's stop either side of them (the order is the
  route's own tracks, then side tracks in the order they are laid; at Tower 18 the straight tracks first). Tracks
  that run within about 25 degrees of each other share long timbers as before.
- The route's own tracks, deck, girders and third rail are swept every 1.25 m where the line curves on less than
  150 m radius (the Loop's corners and the few curves like them), every 5 m elsewhere as before.
- One of the route's other tracks is drawn only between two stations that both have it. (It was carried half a
  station on past its end, which ran its ties 2.5 m beyond its rails and hid the first length of a side track that
  took it on.) No girder is drawn slantwise where the track beside ours ends or begins at once.
- A side track can carry a third rail (two new flags: on its left, on its right), of the route's section and broken
  like the route's where another track comes within its reach. Only the tracks inside Tower 18 are given one; the
  side tracks beyond still have none. ASSUMED sides.
- `src/route.cpp`: where the southbound track begins or ends at once, a train's place is taken from the nearer
  station, not slid across from 0. `tests/test_main.cpp`: the route may be single between s = 10,250 and 10,360.

**The CTA's courses** (`tools/build_cta_paths.py`, both lines) find their own way over the new tracks, and the
Lake Street course is now AS IN 1950: in by its curve onto the Inner track, round the Inner Loop, out by the
reverse curve (it went by the Outer track and a pair of scissors that were never there; the note NOT AS IN 1950 in
the section of 15 December no longer holds). Lengths and calls against before: Ravenswood 21,174 m and 28 calls
(the same), Lake Street 5,745 m and 10 calls (the same; over 6 tracks where it was 11), Metropolitan 8,280 m
(8,286) and 24 calls, Evanston Express 39,255 m and 22 calls (the same; on the Evanston line 48,972 m and 40 calls,
the same). The other six courses do not come here and are unchanged. A course on the southbound line takes that
line's own heights now.

**What the tools changed, against the files as they were.** `route_howard_dempster.cpp`: points s = 10,220 to
10,480 only (plan within 10,255 to 10,375, heights lower by up to 0.6 m), the southbound line's heights, the two
track columns from 10,160 to 10,395, the ground rows 10,245 to 10,360; stops, spans, structure and grid identical.
`branches.cpp`: 1,283 side tracks identical, 15 in the same place and lower (above), 12 old junction and approach
tracks replaced by 7. `branches_evanston.cpp`: the same (900 identical, 16 lower), and its seven junction tracks are
point for point the main line's. `route_evanston.cpp`, `line_evanston.cpp`, `nsl_courses.cpp`, `passing.cpp`,
`old_stations.cpp`: unchanged. The scene was not made again: no building stands within 9.3 m of a new track's centre
line (the scene's own rule is 7 to 8 m). `tools/build_branches.py` needs `build/scene_report_for_route.txt` to be
there (without it the passing tracks' crossovers come out differently; that was so before).

**Left out or not known.**
- A short dead-end track the map of 1930 shows between the two tracks north of the junction: they stand 3.9 m apart
  in the model, which leaves no room. The crossovers worked from the tower (the text: in Lake Street at LaSalle
  Street and in Wells Street south of Randolph Street; the map also draws one in Lake Street west of the junction),
  by which Ravenswood trains reached the Inner Loop late in the evening and on Sundays: that routing is not modelled.
- Where the Lake Street trains' curve in crosses the Outer-Loop-around curve. The map, which is not to scale, draws
  the Outer-Loop-around curve joining the straight Wells Street track first, so that the Lake Street trains cross one
  track. As laid, with every curve reaching Wells Street at one station, they cross the straight track and then, 4 m
  on, the Outer-Loop-around curve, which joins the straight 12 m further south. ASSUMED.
- The true radii, the switches' leads and the diamonds' angles: all follow from our curve's radius, which follows
  from the line's length. With the real 90 ft the junction would be a fifth tighter all round.
- The 1938 air photograph on disk is too blurred under the structure to show a track.
- Signals, the rods and cables from the tower, and walks and railings inside the junction are not drawn (no walk or
  railing is drawn within 16 m of a side track anywhere on the 'L').
- The start screen's maps are bitmaps and were not redrawn.

**Checks.** Quick tests 242,301 checks, 0 failed (two of the route's tests were changed as above). Clark and Lake to
the Merchandise Mart driven both ways (`./build/test segment 8 10`): 15,762 checks, 0 failed, and the same on the
Evanston line (`LINE=1`); Roosevelt Road to Chicago Avenue (`segment 0 12`, 3,825 m each way): 44,625 checks, 0
failed. The quick tests run on the Evanston line fail the same nine checks as before (the North Shore's branches
and signals, which that line has not). The web program builds, with its imports all given by the page.
CTA trains were run for 15 minutes from 8 a.m., noon and 5:30 p.m. and listed, before and after: the same number of
trains out on every service at the end, but for one North-South train fewer at noon (a southbound one that stood at
the subway incline, where such trains leave the model, and had already gone); the nearest two cars of different
trains 6.2, 3.6 and 6.2 m apart (5.8, 3.8, 5.8 before); no train stood on a switch. They were also rendered every
5 s from over the junction for a minute and a quarter of the morning rush: each train keeps its track. Plans drawn before and after with the courses over them; views from the cab both ways, from above and from
the street. Not driven by hand.

**Brought together with the single list of side tracks (one world, stage 1).** The junction was laid while the side tracks
and the CTA's courses were still made once for each line; where this section speaks of `branches_evanston.cpp` and
`cta_paths_evanston.cpp` it describes that state. Since the merge `tools/build_branches.py` runs once, calls
`tools/tower18.py` once and writes one list (`src/gen/branches.cpp`) with the junction's seven tracks in it for both lines,
and `src/gen/junctions.cpp` beside it; `tools/build_cta_paths.py` runs once. Made again over the merged route, the route
file came out byte for byte as the two branches' texts merged; the side-track list differs from the one before only in
sections 43 to 45 (the Wells Street and Van Buren Street tracks, lower by up to 0.74 m) and 51 (the junction: 266 points
replaced by 275); the courses have the lengths and calls given above (Ravenswood 21,174 m and 28 calls, Lake Street
5,745 m over 6 tracks, Metropolitan 8,280 m, Evanston Express 48,972 m and 40 calls over the joined line). The route's
own track is swept every 1.25 m on any curve of under 150 m radius, and in the Milwaukee right-of-way from 5th to 6th
Street in even steps of about 1.25 m as before.

## The churches' outlines: towers stage by stage, five churches rebuilt from photographs and measured heights (0.2.61)

- **What was wrong.** The seven churches modelled in 0.2.42 were drawn by one builder from a short list of particulars, with
  one kind of tower to a church (a square shaft, a belfry, an octagon, one of seven tops), and several of the particulars
  were guesses made without a photograph of the right side. Gone through one by one against photographs, the OpenStreetMap
  outlines, a survey and a National Register nomination for the two in Milwaukee, and for the five in Chicago the county's
  lidar surface model:
  - *Basilica of St. Josaphat* faced south; it faces north on Lincoln Avenue. It was 78 m long and 58 m across the
    transepts (213 ft and 127 ft: 65 and 38.7 m), 9 m off its place, under an egg-shaped dome 23 m tall on a plain drum,
    with little domes on its front towers.
  - *St. Vincent de Paul* faced north; it faces south on Webster Avenue, and its north end is a round apse between two
    sacristies, not a flat wall with a rose window. Its towers were 8 m square and 43 m; they are 5.4 m and 37.7 m.
  - *St. Michael's* had its tower in the middle of the front; it stands beside the front's east end, outside the body,
    11 m square, and the front is a screen wall with a gable and two corner pavilions.
  - *St. Stanislaus* had square shafts, an octagon and green onions for towers, a hall inside, and no west cupola.
  - *St. Ita's* was a low-aisled basilica with a clerestory and a tower of 36.6 m; its walls are 16 m high and its tower
    39.9 m. *St. Ignatius* stood 7 m too far north with a temple portico and a campanile at the wrong corner under a tiled
    pyramid. *St. Stephen's* steeple was a few metres too tall and plain, and the church had no transept.
  - *Madonna della Strada* (its own model, from the Landmarks Commission's report) has the right outline in every part;
    its heights, all guessed, were about a seventh too low and its tower stood 4 m off the nave's wall.
- **The builder.** `src/church.cpp` keeps its walls, pierced windows, stained glass, roofs and insides. A tower is now a list
  of stages in the record (`towers` in `data/churches.json`; `SkyChTower` and `SkyChStage` in `src/skyline.h`): each stage
  its own height, width and plan (square, eight-sided, round), what its faces carry (slit windows in tiers, glazed windows,
  louvres, a clock, a blind arcade, a round window, arches open to the sky with a bell in them), what stands at its corners
  (pilasters, buttresses, piers with urns, pinnacles) and what ends it (a string course, a cornice, a heavy cornice, a
  parapet, a gable over each face); then a top (a spire with lucarnes, a pyramid, an eight-sided bell-shaped dome with
  round dormers under an open lantern, a round dome, a crown of pinnacles, a gabled roof, nothing) and a cross. Two towers
  of one church need not be alike (St. Michael's tower and pavilions, St. Ita's tower and pavilion), and a tower may start
  on the roof (St. Stanislaus's west cupola, St. Stephen's spirelet). Also new: a front gable only as wide as the bay
  between two towers; a great window in the front; gabled hoods over portals; a statue in a niche; a porch (a screen of
  arches under a parapet, or gabled bays); a curved pediment over a portico, and a portico whose columns stand between
  two pylons; a pierced parapet and statues on the piers of the side walls; a transept's great window rising into its
  gable, and lower wings beside its arms; a round apse, and a straight bay of chancel before an apse; a second annex, and
  one answered by its fellow on the other side; a dome on a square podium with an attic and clock dials over its drum; a
  flat ceiling on a cove; a flight of steps before each doorway and porch (a church's floor stands on the highest ground
  under it, so its doors stood over a plinth where the street is lower); and the half dome inside an apse is kept under
  the apse's roof (it stood through it, lamp-lit after dark). A tower's windows above the walls' height are dark after
  dark (they glowed as the nave's do), and clock dials are lit after dark only where a record says so: none does, because
  no source was found for any of the clocks (the first models lit them all).
- **Measured heights in Chicago.** The Illinois State Geological Survey serves Cook County's lidar surface model of 2022
  (`IL_Cook_DSM_2022`, 1 ft pixels; the ground from `IL_Cook_DTM_2022`): every roof, ridge and tower of the five Chicago
  churches as it stands, which for these five is as it stood in 1950 (no source found says otherwise for their masses;
  St. Vincent's fire of 1955 took glass and the inside). It settled which end a church faces and which corner a tower
  stands on, and replaced the estimates of walls, ridges and towers: St. Michael's eaves 16 m, ridge 27.7 m, tower 11 m
  square; St. Vincent's eaves 13 m, ridge 21.5 m, towers 5.4 m square and 37.7 m to the heads of their roofs (the
  published 140 ft is not reached; and the pointed roofs of the photograph of about 1900 are still there); St. Ita's walls
  16 m, ridge 25 m, tower 39.9 m (published: 120 ft); St. Ignatius's eaves 15.5 m, ridge 20 m, campanile 40.3 m beside the
  chancel on the south; Madonna della Strada's walls 14 m, ridge 17.3 m, tower 33.6 m and its cross 37.8 m. A thin spire
  is not in such a surface: St. Michael's is cut off at 61.5 m, where it is still 4 m across. Its height is drawn as
  85.3 m (280 ft, one of three figures in print with 290 and 200): the photograph of 2015, scaled by the measured tower,
  puts the clock gables at 51 to 56 m, where the lidar has the brick ending, and the head of the cross at about 85 m.
- **The records.** Each church's `sources` and `notes` in `data/churches.json` say what its form rests on, with MEASURED,
  ESTIMATED and ASSUMED marked. For the three in Milwaukee, where there is no such surface:
  - *St. Stanislaus* (37 m from the track): the Historic American Buildings Survey's photographs (WIS-159, on Wikimedia
    Commons) show the church before the remodelling of 1966, which is the church of 1950: towers of five stages to
    bell-shaped copper domes with dormers, lanterns and crosses, 167 ft above the street (Professional Roofing's account of
    the restoration of 2018-19, which also has the west cupola and what 1966 took away). Stages ESTIMATED from the survey's
    2008 elevation scaled to the 167 ft. The brick is drawn sooted, as the photographs show it.
  - *St. Josaphat*: the National Register nomination of 1972 for the orientation, the 213 by 127 ft, the towers' 100 ft
    and the dome's girth; photographs for the rest. The height is 65 m (214 ft, Wikipedia) and not the nomination's
    "reportedly 250 feet": seen from far off the cross stands about 2.1 times as high as the towers' roofs, and from the
    park corner the dome's springing is level with the nearer tower's top. Every level between is ESTIMATED.
  - *St. Stephen*: one photograph from the south and the outline: the cross at about 42.5 m, ESTIMATED.
- **Their ground.** `tools/church_tiers.py` (new) writes the landmark records' tiers for the seven from the model's own
  particulars (the body, transept, apse, annexes, porch, towers, dome), so that the ground the scene clears for a church
  is the ground its model stands on, and the height its name board and bells go by is the model's. St. Josaphat's record
  is 65 m now (it was 76), St. Michael's 85 (88), St. Stanislaus's 50 (47), St. Stephen's 42.5 (45), St. Vincent's 38 (43),
  St. Ita's 40 (37), St. Ignatius's 40 (36), Madonna della Strada's 38 (36). The records' descriptions are corrected where
  they said the wrong side or corner. `tools/build_scene.py` was NOT rerun for this (both lines need it at the next
  merge): until then the scene's buildings and trees are cleared from the old footprints, which matters most at St.
  Josaphat (moved 9.5 m east and 6.5 m north), St. Ignatius (7 m south, 7 m west) and St. Michael's (the tower's ground).
- **Left out or uncertain.** St. Josaphat's friary and St. Stanislaus's stair turret and chapel; St. Michael's small cross
  gables at mid length; St. Stephen's transept windows have pointed heads of the usual kind where the real ones are
  flatter and wider; St. Ignatius's roof is not seen in any photograph found (tile ASSUMED); St. Ita's inside (columns
  ASSUMED); whether any of the clocks was lit in 1950; and for the three in Milwaukee every height but the sourced ones.

**St. Vincent de Paul's own ground (after 0.2.61).** With the church turned to face Webster Avenue, a stand-in building
stood before its entrance and another against the apse: the photograph survey had taken the towers' lean across the lot
on the 1938 air photograph for roofs and filled the ground. The record now has its grounds (the lot from the walk on
Webster Avenue to 10 m behind the apse, and from the walk on Sheffield Avenue to 4 m west of the west sacristy), which
drops those two buildings (stand-ins -14103 and -14147) and the trees on it and nothing else. The other seven churches
were looked at from above for the same fault and have none.

## Downtown Chicago's landmark buildings reviewed against photographs (0.2.62)

- **What was reviewed.** Every landmark record between Roosevelt Road and Oak Street, the river's South Branch and the
  lake (latitude 41.860 to 41.905, longitude -87.660 to -87.600): the twelve buildings with models of their own and 69
  drawn from their `tiers` by the general code (`src/skyline.cpp`). Ten of those were left to others while this was
  under way and are not judged here: the Field Building, One LaSalle Street, the American National Bank (Foreman)
  Building, the Bankers Building, the Civic Opera, the Morrison Hotel, the Mather Tower and the American Furniture Mart
  (new models of their own) and the Wirt Dexter and Isabella Buildings (likewise); the review's first pass had found the
  tiers of One LaSalle Street, the Foreman, the Bankers, the Mather and the Furniture Mart wrong in plan.
- **How.** Each building was rendered from four corners and from the 'L' before anything was changed, and compared with:
  OpenStreetMap's outlines and building parts; the orthophotograph (Esri World Imagery); the 1938 air photograph
  (`tools/air_photos.py`); photographs and postcards on chicagology.com and Wikimedia Commons; the Sanborn maps of 1906
  and 1927 and the Ross & Browne map of 1928 reproduced on chicagology.com; and, for whatever still stands, the State
  Geological Survey's lidar surface model of 2022 (IL_Cook_DSM_2022, half-metre cells), read as heights over the street
  beside each building. The lidar is the measured source for roofs and setbacks and decided most of what follows. Its
  limits: it loses the slender tops of several towers (the Palmolive's upper stages, the Pittsfield's and Tribune's
  crowns, the Carbide's campanile, the Steuben's cap), so those stay as their documents give them; and it shows today's
  roofs, so a later rooftop addition can pass for original (noted where suspected).
- **Positions of buildings that are gone** were checked against the streets' centre lines and the width left on both
  sides of each street, not against what stands on the lot now: today's towers stand back behind plazas and are no
  guide to the building line of 1950. (A first note of this review took two such plazas for errors of 22 m and 12 m in
  the Tribune Building of 1902 and the Stock Exchange; both were about 4 m. The Tribune Building's record is unchanged
  and the Stock Exchange moves 4 m.)

### The twelve models

- **Merchandise Mart** (`src/mart.cpp`): corrected. Lidar over the upper street (184.9 m): the main roof 73.4 m (the
  model had 79.0: storeys of 3.62 m, not 4.0), the corner pavilions one storey and a hipped roof over it, 7 m in all
  (they stood 10.6 and 13.6 m over the roof, two storeys of windows), the tower's roof 97.6 m and its apex 107.4 m (were
  103.6 and 112.0; the 340 ft commonly cited fits if taken from the lower level), and the tower 22.1 m wide by 43.45 m
  deep, where it was drawn square: its sides have 16 bays now, the front 8.
- **Auditorium Building** (`src/mart.cpp`): corrected. The tower stood over the middle of the Congress Street front; the
  lidar and the orthophotograph put its roof (71.5 m) 25 m farther west, over the theatre's entrance, 14 bays from
  Michigan Avenue and 4 from Wabash, as the photographs from Grant Park show ("in the center" in Industrial Chicago is
  loose). The stage house (45 m by the lidar) moved to the block's east part, the banquet hall's and theatre's roofs
  with it.
- **LaSalle-Wacker Building** (`src/lasalle_towers.cpp`): corrected. The tower was 18 m wide and carried straight to
  156 m. By the lidar and the photographs of 1950 and 2016 it is a slab 27.7 m wide and 16 m deep whose roof is at
  135.1 m, with two storeys set back from the north and south faces (to 142.9 m), a penthouse (146.9 m) and the beacon's
  stand over it; the beacon's top keeps the cited 512 ft (156.1 m) and the mast of 1950 goes to 165.5 m. The wings 20
  storeys over the base to 81.5 m (were 18 storeys to 80.8 m).
- **Continental Companies (Straus) Building** (`src/straus.cpp`): corrected in height. The model was built to the
  zoning's 264 ft at the main cornice; the lidar has the wings' attic roofs at 88.0 to 88.3 m, the tower's attic at
  106.3 and 113.6 m and the beehive's top at 137.4 m (451 ft), 3.5 per cent more throughout (storeys of 12 ft). The
  475 ft often cited is explained neither by the survey nor by the photographs of 1924 and 1928, which show nothing
  over the beehive; no finial was added.
- **Tribune Tower** (`src/michigan_towers.cpp`): corrected in the rear part. Lidar over Michigan Avenue (186.8 m): the
  rear (east) part's roof 80.8 to 81.6 m and the promenade 96.8 to 97.2 m (the model had 86.6 and 98.6), so the rear
  part ends four storeys under the promenade, not three. The crown is as it was (the lidar loses it).
- **Chicago Board of Trade**: kept. The lidar agrees within a metre at the wings (81.9 against 81.8 m), the tower's
  roof (160.7 to 170.6 against 162.4 to 171.0) and Ceres (184.0 against 184.4). The base's roof is 35.1 to 38.9 m
  (model 37.6) and the inner blocks 92.0 m (model 88.6): not changed.
- **Chicago Temple**: kept. The office block's roof is 82.7 m by the lidar (model 80.0): not changed; the spire of
  1923 and its cross agree with the photographs.
- **Pittsfield**: kept. The base's roof is 83.4 to 84.8 m by the lidar (model 80.3): not changed; the tower is a void
  in the survey.
- **Carbide and Carbon**: kept (base 82.1 to 82.5 m by the lidar, model 80.6).
- **Wrigley Building**: kept. Main roofs 62.2 m under a cornice of 64.0 (model 64.0). Today's annex carries a block
  50 x 17 m at 69.9 m that a photograph from the tower in 1950 does not show; it is rightly absent.
- **Pure Oil (Jewelers) Building**: kept (main roof 85.4 m by the lidar, model 83.4; the corner temples agree).
- **Palmolive Building**: kept. Setbacks 65.6 and 80.5 m by the lidar (model 63.3 and 77.8): not changed; the upper
  stages are a void in the survey. It stands on bare ground where the scene has no neighbours: the scene's limit, not
  the model's.

Triangles, far off and close to: the Mart 873 and 45,801 before, 873 and 46,135 after; the LaSalle-Wacker 1,626 and
24,010 before, 1,648 and 26,748 after; the Tribune 2,877 and 26,854 before, 2,877 and 26,908 after; the Auditorium
(972 and 22,771) and the Straus (2,420 and 27,904) unchanged.

### Roofs for the buildings drawn from tiers

- The general code drew a box, an octagon, a cylinder, a pyramid, a spire or a dome. Four shapes are added for roofs
  over a long plan (`TIER_HIP`, `TIER_GABLE`, `TIER_MANSARD`, `TIER_GABLE_ACROSS` in `src/skyline.h`; "hip", "gable",
  "mansard", "gable_across" in a record): a hip and a gable have their ridge along the plan's longer side (a gable's
  ends upright), a mansard has steep sides to a flat top, and a gable across has its ridge along the shorter side, as
  the pediment over a portico's front has it. The pediments of the Field Museum's two porticoes, of the Art Institute's
  centre and of the Shedd Aquarium's portico were low pyramids and are gables facing their fronts now.

### Drawn from tiers: what changed

- **Sheraton (Medinah Athletic Club)**: rebuilt. The record stood about 20 m too far west and its tower was a guess. By
  the lidar and the orthophotograph the lot is 62 x 30 m with a base to 47 m, the tower over the Michigan Avenue end
  (22 x 18 m to 122 m, a top stage to 130, the drum and the dome to the cited 471 ft), the eastern body to 81 m, and
  the minaret north of the dome. A colour postcard of about 1950 shows the stone a warm buff and the dome a dull gold:
  drawn so [ASSUMED from the postcard's tints].
  The north tower of 1961 is left out.
- **Steuben Club**: corrected: base roof 85 m (was 88), the octagon's stages about 4 m lower, the cap drawn pointed;
  the cited 463 ft kept (the lidar stops at 134.4 m). **Roanoke Building and Tower**: kept (main roof 81.8 m, tower
  130.9, top 138.3 to 138.8 by the lidar against 80, 130 and 137.8).
- **Holy Name Cathedral**: rebuilt. The bell tower was at the north-west corner of the State Street front and stood
  clear of the nave; the lidar and the orthophotograph put it at the south-west corner (the record's own note said
  south-west). The body is 67 m long from the State Street front, the nave's ridge 26.5 m over the street (the record
  had 21.3: the 70 ft cited is the vault inside), the transept 38 m across at 2 m east of the middle, a chancel at the
  east end, gabled roofs; the spire to the cited 210 ft (63.2 m by the lidar).
- **Reid, Murdoch & Co.**: the clock tower's roof is 54.4 m over the street by the lidar (the record had 44), the main
  roof 32. **Moody Bible Institute, Crowell Hall**: only the northern 25 m is of twelve storeys (46.7 m); the southern
  21 m stands at 35.5 m [ASSUMED as built in 1939]. **Montgomery Ward Administration Building**: the record was centred
  on today's outline, which takes in a taller and later building to the south [ASSUMED later]; the eight-storey block
  is the northern 102.5 m, so the record moves 25 m north and 17 m east, the tower (10 m square, its apex 61.6 m by the
  lidar) at its north-east corner. **Montgomery Ward Catalog House**: kept.
- **Stevens Hotel**: rebuilt. The record had a front range on Michigan Avenue with three wings behind; the lidar shows
  the reverse: a podium of 17 m over the lot, north and south blocks of 82 m, three light courts open to Michigan Avenue
  between four wings (87 m), a spine behind them (89 m) and the tall block (104 to 107 m) over the middle of the west
  side, the side the 'L' sees. Red brick between a limestone base and limestone top storeys, not buff (a photograph
  from Grant Park; a tier may name a `colour` of its own now, `tools/build_skyline.py`). The narrow courts in the north
  and south blocks are not drawn.
- **Congress Hotel**: rebuilt from the lidar: the Annex of 1893 46 m, a four-storey part between it and the south block
  [ASSUMED so in 1950], the south block 55.5 m, a lower rear part and a five-storey south end (the record: one block of
  48.5 m). **Willoughby Tower**: rebuilt: the record carried the whole lot to 118 m; the block stops at 82 m and a
  tower of 18 x 13 m rises to 131 m and the cited 438 ft. **Buckingham Building**: main roof 85 m (was 89.5), a raised
  part to 93 m, the low south-east corner. **Standard Oil Building**: 85 m throughout, a U open to the south (the record
  had a 12-storey block with a 19-storey part: the seven storeys of 1927 went over the whole building).
- **The Michigan Avenue wall, roofs by the lidar** (record before): Railway Exchange 72.5 m (62.5; its light court was
  open in 1950), International Harvester 61.5 (51.5), McCormick 80.5 (74.5), Peoples Gas 83.5 (77.5), Lake View 68.8
  (62.5), 624 South Michigan 57.0 (51.5), Michigan Boulevard Building 83.0 (87.5). **University Club** and **Monroe
  Building**: their pyramids are gables facing Michigan Avenue now (ridges 65.6 and 69.2 m). **Blackstone Hotel**: its
  pyramid is a mansard. **Shedd Aquarium**: the entrance hall between the portico and the rotunda, higher than the
  galleries, was missing; heights otherwise agree with the lidar taken over the terrace.
- Kept as they were but for the pediments above: the Art Institute (the lidar's 20.5 and 25.5 m over the avenue against
  19 and 25) and the Field Museum (24.4 and 31.4 m against 24 and 31). Kept: the Montgomery Ward Tower Building (roof
  76 to 82 m, stump 86), McKinlock Court, the Public Library (roof deck 27.2 to 29.6 m inside a cornice cited at
  104 ft), the Adler Planetarium
  (26.6 against 26), Soldier Field, Buckingham Fountain, the peristyle, the band shell and the Congress Drive pylons.

### Gone by now: what changed

- **Central Station** stood 116 m too far south and 40 m too far east, south of Roosevelt Road. The head house stood
  north of the Roosevelt Road viaduct, at the foot of 11th Place (the 1938 air photograph, an air-view postcard of
  1941). The train shed of 1893 was gone by 1950, replaced about 1942 by platform canopies (a HABS photograph): the
  186 m shed is taken out, and platforms with four low canopies [number and size estimated] put south of the viaduct.
  The office block has its steep hipped roof and the waiting room a gable across it, its ridge east-west (the 1938
  air photograph; a photograph from the lake side). The tower stays at the office block's north-east corner, where the
  air photograph's shadows and the postcard have it.
- **Grand Central Station** moves 21 m east and 5 m north to the building lines of Harrison and Wells Streets. Its
  tower's top is redrawn from a photograph of 1922: the shaft to the clock stage, a corbelled stage, a low pyramid to
  the sourced 247 ft (it was a pyramid from 58 m). The head house is raised to its parapets (26 and 24 m, estimated
  from the photograph against the tower; the record had 20 and 18), the shed's arch has canted sides.
- **Federal Building** moves 8 m east. The cross's arms are lowered from 43 m to a cornice at 34 m with gabled roofs
  (the pediments at their ends), and the drum and dome redrawn to the Dearborn Street elevation of 1898 and the
  photographs of 1905 and 1961: a square attic, the octagonal drum, the dome springing at 54 m, the lantern to 297 ft.
- **Hotel Sherman**: the annex of 1925 was drawn 49 m wide, to LaSalle Street; the Sanborn map of 1927 gives the hotel
  74 m of the block's 98 m on Randolph Street, so the annex is 25 m wide.
- Moved to their building lines: the Pullman Building 8 m east and 17 m north (it stood half in the next lot south;
  its roofs hipped), the Republic Building 7 m east and 13 m north, the Cable Building 12 m east and 9 m north, the
  Atlantic Hotel 11 m east and 8 m south, the Chicago and North Western terminal 7 m west and 14 m south, The Fair 6 m
  east and 6 m north (and 104 m wide, not 107), Hotel LaSalle 4 m east and 4 m south (its top storeys a mansard), and
  by 2 to 5 m the Stock Exchange, the Crerar Library, the Mercantile Exchange, the Columbus Memorial, the Unity and the
  City Hall Square Buildings. The Coliseum's roof has canted sides.
- Kept: LaSalle Street Station, the Great Northern Office and Theatre Building, the First National Bank, the Schiller
  Building, the Tribune Building of 1902, Dearborn Station's shed.

### Still assumed or left

- Where the lidar gave a height, the storey heights and window rows inside it are still estimates. The Stevens's
  brick colour is from photographs of the hotel as it stands. The low part of the Congress Hotel, the lower south part
  of Crowell Hall and the extent of the Ward Administration Building are taken as today's.
- Buildings of landmark size that have no record at all, and so are generic blocks or absent: the London Guarantee
  Building, 333 North Michigan, the Trustees System Service Building, the Palmer House, the Daily News Building. The
  ones drawn from tiers that would most repay a model of their own, by how much of them the 'L' and the lakefront see:
  the Stevens Hotel, the Medinah Club's tower and dome, Grand Central Station's tower, Holy Name Cathedral, the Federal
  Building's dome.
- **At a merge:** `python3 tools/build_skyline.py`, then `tools/build_scene.py` for both lines, because ground footprints
  moved (Central Station, Grand Central, the Federal Building, the Pullman, Republic, Cable, Atlantic, the North
  Western terminal, The Fair, the Sherman's annex, the Sheraton, the Ward Administration Building, Holy Name, the
  Congress, the Stevens, the Buckingham and Standard Oil Buildings and the smaller moves): until then the generic
  buildings stand where the records used to clear them.

## The Electroliner's cab rebuilt from the owner's photographs (0.2.62)

Seven photographs of the cabs of 801 and 802 at the Illinois Railway Museum, supplied by the project owner (not committed).
The best is of 802's cab as restored, taken from the compartment's doorway; three are of 801's (one from below, of the
gauges and the fuse boxes; one of the left side with the fan; one of the gauges close to); two look in through the doorway.

- **What was wrong.** The cab was a few boxes and flat discs laid 3 cm inside the interior model's dark compartment, so
  the nose had two insides of different shapes (the interior's straight-sided polygon and the cab's own lining following
  the curved shell), with gaps between them and faces of the one showing through the other. The header over the windscreen
  was one sloping plane across the car, which the photographs do not show. The gauges were discs with a ring of marks and
  no figures, the ammeter's working hand was the red one, and the switches, the controller and the brake valve were blocks.
- **The room.** The cab is now one closed room of its own (`build_cab`, `src/train.cpp`): a flat wall a lining's depth
  (ESTIMATED 6.5 cm) inside each flat pane of the windscreen, parallel to its glass and leaning back with it; a wall 7 cm
  inside the taper of the nose, which carries the lettered corner panel and the motorman's door; the three partitions (as
  the CERA plan draws them, and as the interior model had them); floor and ceiling. The walls are planes and their corners
  the lines where the planes meet, so there is nothing to leave a crack. Every window is an opening with its reveal out to
  the glass, the rubber round it and rounded corners in the lining; the lining laps 3 to 4 cm over the glass's edge, which
  gives the post between the panes its width. The passengers' side of the nose is built the same way with the same
  functions (`nose_passengers`), in the coach's colours and lit by the coach's lamps: it is a second mesh of the leading
  section's interior, `TrainMeshes::interiorIn`, drawn from inside the train in place of `interior[0]`. From outside
  nothing is changed: `interior[0]` with its dark compartment is still what shows through the windows, and the trailing
  end's cab is still that.
- **The model's nose against the cars'.** In the photographs the motorman's pane and the lettered corner panel beside it
  lie nearly in one plane; in the model's nose (measured from the CERA plan) they stand at 37 degrees. The inside follows the
  model's nose. So the gauge board, the notice and the black board of switches hang side by side on the wall over the
  motorman's pane, as the photographs have them, and the board of switches, which reaches past the corner, stands 13 cm
  clear of that wall so that the corner panel's wall can turn in behind it.
- **Sizes** are worked out from the photographs against the header's height in the model (0.71 m from the top of the
  window to the ceiling) and against one another. ESTIMATED: the ammeter's and the speedometer's bezels 0.186 m across (a
  7 in switchboard instrument), the air gauges' 0.155 m (0.83 of that: a 5 in air gauge has a 6 in flange); the board
  0.375 m wide at its top, 0.35 at its foot, 0.41 high, its corners rounded, eight screws; the bezels a pressed ring a fifth
  of the radius wide with four screws, then a dark throat down to the dial (12 mm: the photographs show the dial well back
  from the bezel); the black board 0.347 by 0.64 m, the switch covers 0.109 m across (they are 600 V switches), the
  telephone's box 0.234 by 0.19 m, the notice 0.15 m square, the boxes on the post 0.12 m square, the corner panel 0.33 m
  wide with lettering in proportion (802, A1-CAR, No 2-END, OPEN TRIP COCK SLOWLY, DO NOT SPIT IN CAB), the controller
  0.28 by 0.32 m and 0.70 m high, the brake valve's handle socket 0.9 m above the floor.
- **The dials**, measured on the photographs by the angles of their marks about each pivot, and drawn and driven from one
  table (`gauge_angle`), so the hands read true against the figures:
  - Ammeter (Westinghouse): 0 to 800 A over 100 degrees about a pivot low on the dial, a banded scale, large figures at
    200, 400, 600, small ones at the odd hundreds, the movement's black cover below, a black spade pointer. 802's has a
    red hand as well, standing a little under 600 A: drawn fixed at 550 A (ASSUMED a limit mark). The earlier model turned
    the red hand.
  - Speedometer (General Electric): white on black, 0 to 130 mph over about 275 degrees, and the scale is not even. Three
    photographs of two instruments agree to a few degrees: 19 to 20 degrees for each 10 mph up to 70, then 27, 35 and 25
    degrees to 80, 90 and 100, then 19, 17 and 14 to 130. The table is 0 -135, 10 -116, 20 -96, 30 -76, 40 -56, 50 -37,
    60 -18, 70 +3, 80 +30, 90 +65, 100 +90, 110 +109, 120 +126, 130 +140 degrees from straight up. Large figures at 20, 40,
    60, 80, 100 and 130.
  - The two air gauges (Westinghouse Air Brake): 270 degrees, zero at lower left. The left one reads to 200 lb and has one
    black hand in both cars; its lettering cannot be read, and it is taken as the main reservoir's (ASSUMED). The right
    one reads to 160 lb and is lettered RED CYLINDER, BLACK BRAKE PIPE (read on 801's): the red hand is now the brake
    cylinders', the black the brake pipe's. Pressures are ASSUMED as before (95, 70 falling to 48, 0 to 55 lb).
  - Each has its glass, with a faint highlight; the dials, their figures and the hands are lit after dark (ASSUMED lit from
    within the board's housing: the conduit runs into it, and the fuse box is lettered INST. LIGHT), the rest of the cab
    stays dark, as before.
- **ASSUMED or ESTIMATED otherwise.** The gauge board's housing is turned 17 degrees toward the seat and tipped 13 degrees
  down, so that it can be read from the motorman's eye as the model has it (0.70 m right of centre, 1.50 m back); the
  photographs, taken from the doorway, show it square on and do not settle this. The glass of the diagonal partition and of
  the compartment's door is now from 1.05 to 1.70 m above the floor (it was 0.80 to 1.50): two photographs show it well
  above the windscreen's sill, but not squarely; the diagonal partition is glazed over its rear part only, as one of them
  shows; that the door is glazed remains ASSUMED. The seat (801's is covered in dark red), the coat hook, the ceiling's
  hatch, where the fan stands (before the centre pane, on a bracket), the shapes of the pedal casting and the heater duct.
- **From 801 or from 802.** The cream paint, the board, the notice in its red frame, the lettering 802 A1-CAR and the
  switches' colours (one porcelain cover, four of bronze) are 802's; the fuse boxes with their covers on and their gold
  lettering, the long fuse in its clips, the train telephone's box with its yellow label (TRANPHONE, as it is spelt
  there), the fan and the heat and light bus switch with its wooden handle are 801's (802's fuses stand uncovered).
- **Left out.** The loose cables and tags of the museum's time, 801's blower and the red box by the door, the windscreen's
  wiper, the front passenger seat, the trailing end's cab. The controller's handle and the switches do not move. The brake
  valve's handle is off, as in every photograph (it was the motorman's own).
- **The gauges are further from the eye than they were.** The old board hung on the sloping header about 0.7 m from the
  motorman's eye and nearly square to it (by the old figures); on the wall over the pane, where the photographs have it,
  it is 0.85 m off, up and to the left, and is seen 33 degrees off square (`CABTRIS=1` prints both). It is smaller in the
  view for that, and finer.
- **Light.** The cab's faces are shaded once, as they are built, by how much of the three windows each one faces, over a
  share that reaches everything; contact shadows under the boards and the cabinets are dark patches blended over the
  walls and floor. Nothing in `gfx.h` or the page's shader is changed.
- **Cost.** The cab was 2,252 triangles, its dials 216, three hands of 2. It is 21,110, the dials with their figures and
  glasses 4,424, the four hands 142; the leading section's interior as drawn from inside 3,944 (the one drawn from
  outside, unchanged, is 2,790). All of it is drawn only from inside the train, once, about a metre from the eye; the
  figures on the dials are stroke lettering (`src/lettering.h`), which is where most of the dials' triangles go.
- **Tools.** `CABVIEW` (`tools/shot.cpp`) takes two more things after the controller's place: the field of view, and the
  eye moved in the car (`Sim::cabOff`), for pictures of the cab from other places; `SHOT_W` and `SHOT_H` set the
  picture's size; `CABTRIS=1` prints the triangles, and how the gauge board stands to the eye. The shot list has five more
  cab views (`i13_cab_up_at_gauges` to `i17_cab_up_at_gauges_night`).

## The Wirt Dexter and Isabella Buildings (0.2.62)

Two Loop buildings that are gone today, modelled as they stood in June 1950 by `src/dexter_isabella.cpp`
(`dexter_isabella_model`; the kinds `wirt_dexter` and `isabella` in `tools/build_skyline.py`). Their records in
`data/demolished.json` were moved onto their own lots and carry `"model"` blocks. Triangles close to and far off: the Wirt
Dexter Building 7,168 and 514, the Isabella Building 10,342 and 1,042.

**The Wirt Dexter Building** (630 South Wabash Avenue; Adler & Sullivan, 1887, for R. Deimel & Brothers; a Chicago Landmark
in 1996; burned 24 October 2006).
- **What was wrong.** The record stood 14 m too far west, astride the alley the South Side 'L' runs in: three boxes of
  estimated size with the 'L' structure through them.
- **Where it stands now.** Its depth is the lot's, from Wabash Avenue's west building line to the alley's east line
  (50.0 m, from the lot outlines either side on today's map); its north wall on the lot line that is today 626 South
  Wabash's north wall; its width 20.3 m [ESTIMATED from the plan in *Chicago's Famous Buildings* (four bays by ten of
  iron columns) and the roof on the 1938-39 air photograph]. Its rear wall is 3.4 to 3.7 m from the northbound track's
  centre as drawn and its fire escape 2.6 to 2.9 m; the structure's cross girders end 2.4 m out, so nothing touches.
  `tools/build_skyline.py` did not have to move it.
- **Sources.** The Commission on Chicago Landmarks' preliminary summary of information (September 1991, in the Internet
  Archive's set of the City's landmark designation reports): six storeys; red pressed brick over a base of rock-faced
  Bedford limestone; the middle bay of the front set back, its windows between cast-iron piers, an iron plate girder on
  stone corbels over the middle opening; "Prior to 1934, the top story was damaged by fire, requiring the removal of the
  original colonnaded top story treatment" (so the sixth storey of 1950 is the plain one); on the alley "exposed vertical
  cast-iron members extend almost the full height of the alley facade, joined horizontally by slender iron lintels and
  sills carrying brick spandrels", with "almost floor-to-ceiling windows" that were made smaller in the late 1980s (so
  they are full size here). Its photographs of 1991, Lynn Becker's of 1998 and 2006, the Inland Architect rendering of
  November 1887, the 1938-39 air photograph.
- **The model.** The Wabash front as described; the alley wall of seven bays between six perforated iron members, each a
  web cut with a row of openings, glazed nearly from floor to ceiling; the brick elevator shaft at the north-west corner
  with quoins up its angle, and a tank on a steel stand above it; fire escapes; the plain side walls; a flat roof with
  skylights and bulkheads.
- **ESTIMATED.** Every height (no measured one was found: the base 5.3 m, storeys of 3.85 m, the roof 24.6 m, from the
  photographs' proportions); the width; the colours and their soot.
- **ASSUMED.** That the fire escapes and a house tank on the stand were there in 1950 (the stand was empty by 1991); the
  side walls' few windows; the roof's forms; plain shop fronts (no photograph of about 1950 was read: the City's
  landmarks page has one and refuses automated requests). The steak house's sign of 1967 is rightly absent.

**The Isabella Building** (21 East Van Buren Street; Jenney & Mundie for Levi Z. Leiter, 1893; cut down after a fire in
1974; razed 2004).
- **What was wrong.** The record stood 17 m too far west, on the alley and the Second Leiter Building; its top was a box
  under a pointed pyramid and its description gave it "copper-clad bay windows" that no photograph shows.
- **Where it stands now.** On the south side of Van Buren Street at the east side of the 20 ft alley between State Street
  and Wabash Avenue, as the Sanborn map of 1906 has it (reproduced by Chicagology), placed from the Second Leiter
  Building's outline across the alley (OpenStreetMap way 124873929): 14.0 m (46 ft) on Van Buren, 23.8 m (78 ft) deep,
  80 m from our track. It faces the Van Buren Street 'L' directly.
- **Sources.** Rand McNally's *Bird's-Eye Views and Guide to Chicago* (1893): 46 ft wide, 78 ft deep, 165 ft high, eleven
  storeys. The Sanborn map of 1906: "125' to eaves, 155' to peak". The Inter Ocean (9 October 1893), the photographs of
  1893 and 1897 and the architects' drawing of 1892 (all on Chicagology's page); Preservation Chicago (2004) on the fire
  and the upper five floors' removal; the Tribune's photograph of the demolition (15 March 2004), on which the east wall's
  bays still read 2, 2, 3, 2, 2.
- **Which face is which.** The broad five-bay face of the 1893 photograph is the 78 ft east side; the Van Buren front is
  the narrow one of three bays (2, 1, 2 windows): worked out from each face's width against the 125 ft to the eaves, the
  drawing and the 1897 view west along Van Buren Street.
- **The model.** Two storeys of banded stone with a round-arched doorway on Van Buren; six storeys of windows between
  continuous piers; a ninth storey of round-headed lights under flat arches and a tenth of narrow round-headed openings
  under a corbelled cornice at 38.1 m (125 ft); a steep hipped slate roof with a low upper roof in sheet metal to 47.2 m
  (155 ft), dormers on its slopes, a flue; common brick to the alley and the rear.
- **ESTIMATED.** The storeys' heights within the Sanborn's 125 ft; the colours.
- **ASSUMED.** That the roof and dormers of 1893 to 1906 still stood in 1950: no photograph of about 1950 was found. The
  dormers of the west and rear slopes; the alley and rear walls; which parts were copper. The finials and cresting of
  1893 (the 165 ft) are not drawn.

## The McJunkin Building (0.2.62)

The McJunkin Building (4520-4570 North Broadway at Wilson Avenue; Marshall & Fox, 1923, completed 1924; still standing),
until now two boxes on the map's grid, is modelled as it stood in June 1950 by `src/mcjunkin.cpp` (`mcjunkin_model`; the
kind `mcjunkin`). Triangles close to and far off: 11,443 and 1,233.

- **What was wrong.** The old boxes, 76 by 136 m on the grid, stood 5.7 m from the end of Lower Wilson's west track; the
  building lies along Broadway's diagonal, which the boxes could not follow.
- **The plan.** The City's footprint (OpenStreetMap way 210382058), with which the Cook County lidar surface of 2022
  (Illinois State Geological Survey) agrees within a metre: the Broadway front straight for 137.5 m, 25.3 degrees east of
  south; a corner curved on a radius of 7.3 m; 10.5 m on Wilson Avenue; 18.3 m deep for the southern two thirds, the rear
  wall then closing on the front to 14 m at the Wilson end; a one-storey annex in a notch at the back. chicago-l.org gives
  the building 465 ft. The model's frame runs along Broadway (`grid_deg` 25.27). The record's tiers are seven bands that
  follow the diagonal, for the scene; the model draws the true outline.
- **Clear of the yard.** The true outline is at least 7.4 m from the nearest yard track (the east ramp track's end),
  3.9 m from Lower Wilson's side platform and 6.8 m from the island platform as drawn: nothing is fouled, and
  `tools/build_skyline.py` did not have to move it. The Wilson shops' model and the station are untouched.
- **Heights** (lidar): the roof 12.9 m, falling to 12.6 m at the rear; the front parapet 13.9 m, 14.3 to 14.7 m over the
  projecting bays, which lie at 0-3.2, 19-24, 45-59, 79.5-84.5, 104.5-119 and 134-137 m from the Wilson corner.
- **The front.** The National Register nomination of the Uptown Square Historic District: a block that "commands a full
  city block", "ten extruding bays with rusticated terra cotta blocks, two two-story Ionic pilasters in three of the
  bays, a dentillated terra cotta cornice and ornamented terra cotta parapet"; its photograph 20; photographs of 2003,
  2011 and 2025. Plain runs of windows between the projecting bays: a narrow one at each end, the two narrow ones that
  held the entrances to Lower Wilson's platforms (chicago-l.org; the lower station closed on 1 August 1949, so the
  doorways are drawn shut), and two wide ones, each a pair of pedimented bays about three windows between Ionic
  pilasters, as the corner is between its two.
- **The name.** McJUNKIN on the corner's parapet, from a photograph of 1955 (Uptown Update, 2011); the letters were gone
  by 2003. [That they were there in 1950 ASSUMED.]
- **ESTIMATED.** The storeys' levels within the lidar's 13.9 m; the number of windows in each plain run (6, 8, 8, 8, 6,
  which makes 57 a floor; the nomination says 108 windows in all and the model has 114); the pediments' tops; the colours.
- **ASSUMED.** The rear wall's windows and doors (no period photograph of the back was found; its outline, the annex and
  the chimney, 18 m, are from the lidar and the 1938-39 air photograph); the shop fronts of 1950 as plate glass under a
  transom band. The shops' signs and awnings of the 1955 photograph are not drawn.

## The North Side Sewage Treatment Works (0.2.62)

The Sanitary District of Chicago's works at Howard Street and McCormick Boulevard ("built in 1927 and placed into service
in 1928", "in operation since October 3, 1928": the Metropolitan Water Reclamation District; today the O'Brien Water
Reclamation Plant), until now three estimated boxes for one hall, is modelled as a whole as it stood in June 1950 by
`src/sewage_works.cpp` (`sewage_works_model`; the kind `sewage_works`). The record in `data/prominent.json` ("North Side
Sewage Treatment Works - Pump and Blower House") stays at the Pump and Blower House, 331 m south of the Skokie Valley
track at 18.76 mi, and the model lays the rest of the works out from that point; it now carries a `"model"` block and a
`"grounds"` box. Triangles close to and far off: 54,491 and 2,908. The works lies along the south side of the line for
700 m: the nearest tanks are 22 to 27 m from the nearest track.

- **What was wrong.** The record described "tall round-arched windows and ornamental stonework" in "brick-and-limestone"
  and said "No chimney confirmed". The District's photographs show square-headed steel sash between brick piers, pale
  terra-cotta trim, battlemented towers, and a lettered brick chimney.
- **Sources.** The Sanitary District's own dated construction photographs, as the Metropolitan Water Reclamation District
  has posted them with captions (collected at industrialscenery.blogspot.com, "MWRD's North Side (O'Brien) Water
  Reclamation Plant"): no. 13360 of 30 June 1927 and no. 13437 of 31 August 1927 (the Service Building, its water tower
  and chimney, from the south-west); no. 13605 of 19 November 1927 (the Grit Building's front); 27 December 1927 (the long
  building with the tower); 3 February 1928 (the works from beyond Howard Street: the Pump and Blower House's south side,
  the tower and the chimney); no. 14221 of 3 August 1928 ("the final settling tanks and operating galleries"); no. 14277
  of 6 September 1928 ("the south and east sides of the Pump & Blower Building"). The District's Open House Chicago
  papers of 2018-19 (mwrd.org): the Service Building "houses the boilers for plant heating, the storeroom, and all trades
  shops. Inside the tall tower is a large water tank that has a 150,000 gallon capacity"; the Pump and Blower Building's
  "six main sewage pumps and seven blowers". The Cook County air photograph of 1938-39 and the Cook County lidar surface
  of 2022 (both Illinois State Geological Survey); OpenStreetMap's outlines.
- **How the plan was made.** The tanks were measured on the 1938-39 photograph and checked against the lidar, which
  still shows them: the aeration tanks' walls every 5.33 m, twenty-four channels to a battery; the galleries; the
  settling tanks' rows. Buildings that both show were given the lidar's outlines and heights. What the lidar shows and
  the photograph does not (a building near the Grit Building, a round tank, the ultraviolet plant of 2016, a steel stack)
  is left out; what the photograph shows and the lidar does not (the chimney) is drawn.
- **The Pump and Blower House.** A hall 85 by 44 m with a tower at each corner and a tower block on each long side, its
  length 11.4 degrees south of east (OpenStreetMap way 211797349). Lidar: the roof 17 m, the corner towers 20 to 21 m, a
  lower block (10 m) in the south side's recess, two monitors with ridges at 22 m. From the 1928 photographs: dark brick
  on a stone base, three tiers of windows two lights to a bay, pale stepped crests on the piers, battlements, the pale
  terra-cotta doorway on the McCormick Boulevard end beside the south-east tower, a flagpole. Its windows are lit all
  night [ASSUMED from the pumps and blowers running round the clock].
- **The Grit Building, the Service Building, the long building with the tower** as their photographs and the lidar have
  them (the facts are in the source file's comments). The Service Building's water tower stands 39.5 m (lidar).
- **The chimney** (gone today). A tapering round brick stack with a flared head, lettered SANITARY DISTRICT down its
  upper half. Its place, 35 m north and 5 m east of the tower: where its own image and its shadow meet on the 1938-39
  photograph, which the photograph of February 1928 bears out. Its height, 53 m [ESTIMATED, about 175 ft]: on the 1928
  photograph it stands a third higher than the tower, allowing for its being further off; its shadow on the 1938-39
  photograph is over 100 m long (the tip is lost at a seam of the mosaic) where the tower's is about 82 m. The letters
  face south-west [ESTIMATED: the two photographs of 1927, taken from there, show them square on; whether another side
  was lettered is not known].
- **The tanks.** Three batteries, each a field of aeration channels 128 by 130 m with an operating gallery (128 by 8 m,
  7 m high) across its north end and ten square final settling tanks (22.4 m, in two rows of five) beyond; twelve round
  tanks 21.3 m across in a row along the north edge. Water in all of them. The lidar has the tanks' walls level with the
  lawns and the water 0.6 m below; the model draws both 0.55 m higher so that the water clears the ground model, and
  each building stands on the ground model's own height (the Grit Building 1.2 m above the Pump and Blower House's).
- **The grounds.** The record's `"grounds"` box (694 by 374 m, from the west battery to McCormick Boulevard and from the
  line's fence to Howard Street) keeps other buildings and trees out. The North Shore Line's substation yard at 18.86 mi
  is north of the track, outside the box, and nothing of it was changed.
- **ESTIMATED.** The chimney's height and girth; the parapets over the lidar's roofs; the windows' levels; all colours
  (the photographs are black and white).
- **ASSUMED.** The sides no photograph shows (the Pump and Blower House's north and west, the backs of the other
  buildings) like those one does; that the Service Building's lower north part was the boiler house; what the round
  tanks were, and the tanks' bridges and cabins, which are simplified; a line of froth in each aeration channel; an
  outbuilding north-east of the Pump and Blower House (on today's map and the 1938-39 photograph) as plain brick.
- **NOT DONE.** The long building's name and use were not found. A grid of eight plots south of the batteries on the
  1938-39 photograph (x -3548 to -3447, z -48 to 4) was not understood and is not drawn. The works' roads, fences, lamp
  standards and planting are not drawn. The pointed arch of the doorway is drawn round.

## The scene made again for the Wirt Dexter, Isabella and McJunkin Buildings and the sewage works (0.2.62)

`tools/build_scene.py` was run again with the four records in place (and once more for the Evanston line, whose scene
does not change).
- `data/howard_dempster_buildings.csv` changes in eleven rows. In the Loop: the stand-in that stood on the Isabella
  Building's lot (-7868) and the one across the Wirt Dexter Building's front (-7818) are gone, a stand-in (-7871) returns
  to the ground the Isabella's old record covered, and 634 South Wabash Avenue (OpenStreetMap way 149119625, built 1892,
  two storeys), until now kept out by the Wirt Dexter's old record, stands as an ordinary building beside it. At the sewage
  works seven rows go, because those buildings now belong to the works' record: the three operating galleries, the long
  building with the tower and the outbuilding (all five were ordinary buildings "kept" from the 1938-39 photograph), and
  the Grit and Service Buildings (both had been dropped, wrongly: "not on the 1938 air photograph" and "district not built
  up by 1950"). Nothing changes at the McJunkin Building.
- `src/gen/scene_howard_dempster.cpp` changes throughout, because five outlines leave the list of buildings and every
  later building's place in it shifts; the scene is otherwise as it was.
- **NOT DONE.** The Second Leiter Building (still standing, across the alley from the Isabella's lot) is not in the scene
  as itself: stand-ins occupy its ground. That is outside this work.

## Bridge abutments rebuilt (0.2.62)

What was wrong, by renders from fixed cameras at fifteen bridges before and after:

- **A railway abutment was six loose pieces.** A breast block across the formation; two wing slabs 0.6 m thick flared
  30 degrees, standing clear of the bank like fins; behind each wing three triangles of "earth" in one flat colour that
  matched neither the bank's shape nor its colour; and under each wing's outer end a skirt drawn twice on one plane, which
  flickered. The ground did not step at the wall: only the formation fell away, square across the track (set back behind
  a wall on the slant and patched with a quad of cinders), while the bank beside it ran on and sloped out into the street
  over the strip's 10 m rows. And the cut that brings the ground down to a street reaches 16 m from its middle, so for some
  6 m behind every abutment the bank had been dug away: the wings stood before a hollow.
- **Nothing met the wall.** Ballast, deck and girders changed over at the nearest 5 m, up to 2.5 m short of the abutment or
  past it, and on a bridge on the slant each track's girders were set off from the next in 5 m steps. The retaining walls
  of the embankments ran on up to 10 m past an abutment into the street, or stopped short of it. A pier stood every 24 m
  whatever was below: in the middle of a two-lane road (Half Day Road, Oklahoma Avenue).
- **Concrete lit from the wrong side.** The breast walls, every retaining wall of the North Side and Evanston embankments
  with its coping, the side walls of the side tracks' fills and the fascias of every street bridge's deck had their faces
  turned inward: dark slate in the sun and bright in the shade, at every hour.
- **A street bridge's abutment did not belong to its deck.** A slab stood parallel to the track 6.4 m out, while the deck
  changed from open to filled at the nearest 5 m point of the street, square to the street. Its "wings" were triangles
  without thickness; the deck's fascia ran out into a triangle; the fill's banks were a lawn green whatever the land about
  them. And the bridge was placed by the scene's record of the crossing, which is to the nearest 10 m of the line with the
  street's direction only roughly: College Avenue's lies 15 m from the street and 16 degrees off it.
- **The North Side embankment's street subways** were drawn as black steel through-girder spans.

What each kind is now (`src/world.cpp`: `abut_init`, `build_terrain`, `rail_abutments`, `bridge_piers`, `subway_decks`,
`over_geo`, `street_abutments`, `ribbon`, `retaining_walls`, and the side tracks' spans in `build_branches`):

- **The railway over a street, a stream or another railway.** One wall in the plane of the bridge's end, closing the whole
  section of the bank: the breast across the tracks with the bridge seat on it under the girders' ends and the back wall
  behind them up to the ballast; a pier at each end of the seat, a little forward of the breast and up to the top of the
  bank; and beyond the piers the wings in line with the breast, their tops falling with the bank's own slope to nothing at
  its foot. All faces vertical. This is the form of the Elgin, Joliet & Eastern's bridge over the North Shore itself at
  North Chicago (1905: one concrete wall with the seat in its middle and the wings' tops sloping down either side) and
  of Colfax Street on the Evanston embankment (1930: abutment and wing in one plane, the wing's top sloped), both in
  photographs at johnmarvigbridges.org (bridges 868 and 1827). A street on the slant has its abutments parallel to it, as
  before (more than 50 degrees off square: built square).
- **How it meets the bank.** The ground itself now steps along the wall's line: the strip's row there is doubled, the same
  places at two heights, and about a bridge on the slant the rows lie on the slant with it. Behind the wall the bank keeps,
  right up to it, the section it has 14 m back, where the street no longer pulls it down; before the wall the ground is the
  street's, taken 5 m in. The wall is built on those two rows, so its top is the bank as drawn (a coping 0.25 m above it)
  and its foot is below the street as drawn, whatever the bank's height, width or slope, with fill on both sides or on one.
  Only the railway's own bank counts (out to its foot: the first surveyed column with nothing 0.3 m lower beyond it); a
  street's own dip under the bridge is not walled but slopes as it did. Under a span the ground under the tracks is no
  higher than the street comes out either side (the lowest surveyed column out to 25 m along the row): the survey cannot see
  under a wide deck.
- **What rests on it.** Ballast ends and deck and girders begin on the wall's own line, on the slant where the bridge is
  (the sweep's station nearest a bridge's end is moved onto it). Retaining walls end on it, and the pier at the seat's end
  carries their face on to the street.
- **Piers.** Over a street none stands in the roadway. Where both abutments are 2.4 m or more behind the kerbs a bent stands
  along each kerb, parallel to the street: of steel on a plate-girder bridge, a cross girder on knee-braced columns, as at
  Dodge Avenue (1925) and at Ridge Avenue, Evanston (1930) (johnmarvigbridges.org 2675, 1826). Over water or another
  railway, a concrete wall pier about every 24 m as before.
- **The concrete subways of the track elevation.** Between retaining walls at both ends, on the North Side main line north
  of the steel (1914-22) and the shorter spans (under 34 m) of the Evanston embankment: a concrete slab from abutment to
  abutment with a fascia girder along each edge in the plane of the retaining wall, its top the wall's own coping at the
  level of the tracks; concrete bents at the kerbs, and down the middle of a roadway 11 m wide or more, each a row of
  square columns under a beam with haunches; the abutment a plain wall from one retaining wall to the other. From
  chicago-l.org: "the concrete bridge deck spans supported by concrete piers on the sidewalk and in the center of the
  street are typical of the North Side track elevation completed in 1922" (Berwyn and Jarvis pages), with photographs of
  Jarvis, Granville, Loyola (1916: "rows of arched viaduct supports") and of Argyle about 1940; and Colfax, Hamlin and
  Simpson Streets in Evanston (1930: concrete slabs on arched piers; johnmarvigbridges.org 1827-1829). The longer spans of
  the Evanston embankment keep plate girders on steel bents (Ridge Avenue, 1930, is so).
- **A street over the railway.** The bridge is centred on the street itself, where its own line crosses our track, and
  takes the street's direction there; the deck's ends and the abutments' faces are planes parallel to the track. The
  ground about it is judged as it is drawn (the survey's, cut down to the other tracks that lie beside ours), not by the
  survey alone.
- **A street over the railway on fill** (Deerfield Road at Briergate, 32.0 mi, whose bridge spans the North Western's
  tracks too; Green Bay Road at Lake Bluff, 39.8 mi; College Avenue, 86.2 mi). At each edge of the tracks a closed
  abutment parallel to the track: the breast under the deck's end, a post at each corner of the deck standing up past the
  parapet, and wings in line whose tops fall with the fill's own banks into the ground. The fill's banks are cut on the
  wall's face (and carried on to it on the side where, on the slant, they stopped short), and are the colour of the land
  about them.
- **A street over the railway in its cut** (Chicago Avenue, Custer, Ridge and Asbury over the cut west of Howard Street,
  1925; and wherever the ground 10 m beyond the tracks' edge stands within 2.2 m of the deck). No wall at the tracks: a
  concrete bent at each edge of them, two columns under a beam, and the deck carried on over the cut's slope to its rim,
  with a bent every 12 m of a long end span and a low abutment at the rim where the street still stands on fill (no bent
  where the rim is within 4.5 m of the tracks' edge). Asbury Avenue was so: chicago-l.org's photographs of the bridge
  building in 1925, from a North Shore cab in the 1960s (three openings, a pier either side of the two tracks, grass
  slopes under the end spans) and before its rebuilding in 2002. The highway bridges of the Winnetka grade separation
  (1938-43) were "continuous beam" bridges on piers over earth slopes likewise (R. L. Anderson's account, condensed in
  First & Fastest, summer 2025, with a photograph of the Elm Street bridge building).
- **A side track on its own span beside ours** ends on the abutments' own lines (on the slant with them) and has an
  abutment of the same form and concrete in the same plane: breast, seat, piers, and wings down its shoulders' slope. A
  side track's fill between walls that ends where the track goes on over steel (the tracks over our cut north of Howard
  Street) has an abutment across its end from wall to wall.

ASSUMED: every dimension (a railway abutment's seat 0.75 m deep and 2.03 m under the rails, its piers 0.6 m wide and 0.1 m
forward of the breast, its wings' faces 0.15 m back from it, coping 0.25 m; the subway's slab 1.95 m and fascia 2.35 m
under the rails; a street bridge's seat 0.55 m, its posts 0.9 m wide to 1.15 m over the roadway; bents' members); that
every bridge not photographed was
built as those that were; which Evanston spans are concrete (by length alone); the piers' places (by today's street
widths); that the highway bridges on fill had closed abutments (open ends on spill-through slopes were as common by the
1930s); a street bridge's parapet (plain, as before).

Left out, though recorded: the open concrete "skeleton" abutments of Hartrey Avenue and of both ends of the North Shore
Channel viaduct (1925), drawn as closed walls; Dodge Avenue's two short approach spans each end (its bents stand at the
kerbs); the fluted corner pylons, panelled breast and return wings of the state's grade separations of 1937 on the Skokie
Valley Route (Deerpath Road; johnmarvigbridges.org 1818); panels and joints in any face; true arches between a concrete
bent's columns (haunches stand for them); the station houses and stores that filled the embankment at the North Side's
subways; the arch over the Pike River north of Kenosha (1906), drawn as a girder span. A side track's girders still end
square where the abutment is on the slant (a gap of up to 1.3 m at one corner on the sharpest). A footpath that climbs a
bank across a wing's line (Noyes Street) steps there with the ground.

The Wilson to Howard drive's old failures ("the rails are only N m over the ground under the bridge", 32 of them): 17 are
gone. They were the southbound track at the ends of bridges on the slant (the ground stepped square across all four
tracks, and the bank's slope lay under the far ones) and spans under which the survey shows the bank carried across. The
test now asks the world whether the train's own track is on the bridge (`world_on_bridge`: between the abutments, on the
slant), and where it is not, checks that the ground there is the track's bed. 15 remain, none in the abutments: 13 under
our track at Howard Street (s = 26,858 to 26,872), where the route's rails stand only about 3.0 m over the land at every
surveyed column out to 40 m both sides from s = 26,800 to 26,950 (the even grade `tools/build_route.py` puts through
Howard), the street being at the land's level, so that the girders hang a metre over the roadway; and 2 under the steel
structure at Wilson (s = 20,745 and 20,758), where one surveyed column (8 m beyond the leftmost track) stands 4 to 5 m
above its neighbours for two stations. Both are the route's and the survey's data, not the bridges' drawing.

## Tower 18's two crossovers, and the Ravenswood round the Inner Loop late in the evening and on Sundays (0.2.62)

The open item was: "Tower 18 worked two crossovers (south of Randolph/Wells, and on Lake at LaSalle) that moved
Ravenswood trains to and from the Inner Loop track (as they ran late evenings and Sundays). Give the Ravenswood course
an alternative over the Inner track and let the junction logic choose it when the player's express is close behind, so
the express keeps the Outer track clear." The owner's ruling while it was in hand: history decides, lay and work only
what 1950 had.

**What 1950 had (the sources).**
- Tower 18 held two interlocking machines. One, of eleven levers, worked the junction. "The other machine had seven
  levers and controlled two crossovers: one just south of Randolph/Wells, and one just east of the junction on Lake
  Street at LaSalle. This second machine was used to switch Ravenswood trains to and from the Inner Loop track during
  off-periods when all trains were routed via the Inner Loop to save the cost of several agents on the Outer Loop. As
  such, it may have been installed early in the CTA period (this routing was instituted on January 15, 1950)"
  (chicago-l.org, Tower 18). A towerman's captions to his photographs of 1962 on the same page call them the
  "outer-to-inner" and the "inner-to-outer Loop" switches, the first protected by a signal for the Lake Street trains
  south of Randolph and Wells, the second set for a Ravenswood train standing at Clark and Lake. The one in Wells Street
  is "the Washington/Wells crossover two blocks south" of the tower.
- The Ravenswood's route history (A. Kristopans, irm-cta.org): 31 July 1949, "Kimball to Outer Loop via Elevated day &
  evenings"; Sunday 15 January 1950, "Rerouted via Inner Loop late evenings and Sundays"; 28 July 1951, Inner Loop on
  Saturdays; 18 May 1952, Inner Loop "Mon-Fri midday and early evening" as well (which is why the towerman of 1962 says
  "during non-rush hour"). So in June 1950: the Outer Loop by day and in the early evening, Monday to Saturday; the
  Inner Loop late in the evening and all day Sunday.
- Each train called at Randolph and Wells on the Outer track, crossed to the Inner track between there and Madison and
  Wells, went round, called at Clark and Lake on the Inner track and came back to the Outer between there and the tower.
- NOT FOUND, and so not done: any source that a local was turned onto the Inner track to let a North Shore train by.
  The routing was by the hour and the day, to save station agents. What history does give the express is this: in the
  hours the Ravenswood was on the Inner Loop, the North Shore's were the only trains on the Outer (the Evanston Express
  ran in rush hours alone).
- Towers 12 and 8: no crossover of 1950 was found for either beyond its own junction. The ones today's map has in
  their approaches stay left out, as before.

**The crossovers** (`tools/tower18.py`, `crossovers`; laid last by `tools/build_branches.py`). Each a curve away to the
frog's angle, a straight, the same curve back; exact, at the junction's level, their timbers giving way to those of the
tracks they join; no bents of their own, no third rail.
- In Wells Street, off the Outer (west) track southwards onto the Inner: from 241.0 m south of our Lake Street track to
  278.9 m, where the centre line of Washington Street crosses. 38.03 m over all between tracks 3.95 m apart.
- In Lake Street, off the Inner (south) track westwards onto the Outer, which is our own northbound track: from
  s = 10,195 (13 m east of the centre line of LaSalle Street) to s = 10,232.7; 37.74 m between tracks 3.90 m apart. It
  ends 53.6 m short of where our curve begins.
- ASSUMED: No. 6 frogs (1 in 6) and curves of 87 m (285 ft): with them a crossover between these tracks is 38 m long,
  which is the length of the one today's map has at Washington Street. ASSUMED too: each one's place to within some
  20 m, and that each was a single crossover of the hand the Ravenswood took (the text says "two crossovers"; the map
  of the junction "between 1913 and 1969" on the same page draws a pair of opposite hands in Lake Street each side of
  the junction, and one caption says "crossovers").
- Today's map had a pair of scissors at Washington Street, the map's few points made into curves, its two hands
  5.5 m from where they are now. It is taken out and laid again true. Its other hand, from the Inner track to the
  Outer, is NOT of 1950 as far as any source goes. It is kept for one reason: the Metropolitan trains' course leaves
  the Loop by it. Tower 8 as laid (0.2.26, two curves each way) takes a train west from the Outer track of Wells
  Street; in 1950 those trains left from the Inner track at Tower 8. Take the hand out and their course goes by the
  Lake Street crossover, 69 m of our own track and the Outer-Loop-around curve (it was tried: 8,286 m). It can go when
  Tower 8 is laid as it was.

**The second course** (`tools/build_cta_paths.py`, "Ravenswood by the Inner Loop"). As the Ravenswood's to Randolph and
Wells; over the Washington Street crossover; round the Inner Loop; back to our own track by the Lake Street crossover;
north as before. 21,156 m, 18 m shorter than the other round the Loop's four corners; calls at the same 28 stations;
point for point the same as the Ravenswood's course for its first 9,231 m, to the facing points. It is the last in the
list, so every other course keeps its number and the times its trains start. No train starts on it (`when` 3). It takes
its two crossovers at the Loop's own 15 mph.
- The other courses, against the file before: nine are the same to the point. The Metropolitan's is the same way
  through the tracks and the same 8,280 m and 24 calls; its last 600 points (from the scissors on) lie up to 0.78 m
  from where they were along the same rails, the scissors having moved. It had to be told to keep to the Inner track
  at Randolph and Wells (twice: it goes round once and three quarters): with the new crossovers the way round by the
  Outer track came out as short within a few metres.

**The choice** (`src/cta.cpp`). The two courses are one up to the facing points at Washington Street, so a train is
turned from one to the other by changing the course it is on, nothing else. The towerman sets the road while the train
is between 260 m short of the points and the last place it could still stop short of them; in practice as it leaves
Randolph and Wells. `cta_inner_loop_hours`: Sunday, all day; any day from 9:15 p.m.; and on to 5:30 a.m. ESTIMATED:
9:15 p.m. for "late evenings" (the hour the same history's "early evenings" of the skip-stop service end by the CTA's
leaflet of January 1950); the small hours (in 1950 no Ravenswood train came to the Loop between 1:00 and 5:30 a.m.;
the model still runs them).

**At a crossover of its course** a train
- starts over it only if nothing would stop it before its last car is off it and standing on the next track; otherwise
  it waits 12 m short of the points on the track it is on, or at the platform if it stands within a train's length of
  that place (Randolph and Wells);
- once past that place has the road: it does not give way, and others give way to it;
- kept waiting ten seconds at a stand, is given the road ahead of the next train making for the same rails (ASSUMED
  working: a towerman clearing the Outer track);
- coming onto the player's track (Lake Street, northbound), waits for a moving train that will be at the switch within
  three quarters of a minute, and for a standing one within 45 m of it; it never goes in front on the mere count of
  seconds, as trains at other junctions do after 40 s.
None of this touches a course without crossovers of its own, which is every other course.

**Found on the way.**
- Five pairs of platforms that were never there. The five stations of the southbound Loop line (Randolph and Wells to
  Dearborn-State-Van Buren) have their place given along that line. The loop that builds the closed local stations of
  the Skokie Valley took them for stations of ours at the same figure, and stood a pair of weathered platforms with
  lanterns beside our own track, 14 m to 90 m beyond it: in Lake Street at LaSalle Street (s = 10,159 to 10,235, right
  where the crossover is) and at Dearborn Street (9,909 to 9,985), and in Wabash Avenue at three places (8,939 to
  9,015; 9,199 to 9,275 and 9,544 to 9,620, through the platforms of Madison and Randolph). Gone (`src/sim.cpp`).
- No Inner Loop platform at those five stations: only the Outer track's was built, and the Lake Street and Metropolitan
  trains stood at nothing. Each now has its Inner platform, house and stairs outside the Inner track (the track is
  found by its points: 3.95 m off in Wells Street, 4.0 m in Van Buren Street), as each Loop station had.
- A stand-off at Clark junction between a Ravenswood train and the North-South trains (`src/cta.cpp`). The Ravenswood
  crosses the southbound North-South track there on a slant 60 m long. A Ravenswood train already too near to stop
  short of that track braked all the same for a North-South train making for it and came to a stand with its front
  just on the track; the North-South train stopped 25 m from that front, which is on rails the Ravenswood had still to
  pass over; each then stood for the other, and every North-South train behind them. It was seen on a Sunday at noon
  with the Ravenswood round the Inner Loop (its trains are at Clark junction 18 m of running sooner): one stood 693 s.
  Nothing in it belongs to the Inner Loop, so it could have come at any hour. Now a course train that can no longer
  stop short goes on over, and a North-South train stops for the rails a course train is running onto (80 m ahead of
  it, if it is under way and giving way to no one), not only for those it stands on. After it: 3,000 s from noon and
  from 6 p.m. on a Sunday with no train held over 100 s. On a weekday the same trains run as before (the counts under
  Checks), a few of them some seconds earlier or later at Clark junction.
- The North-South train "one fewer at noon" noted when Tower 18 was laid. It is the same southbound train, a few
  seconds sooner at the subway portal (s = 14,745): before Tower 18 was laid it stood at s = 14,789, 44 m short of the
  portal, at the 900th second and was counted; with Tower 18 laid it had gone in between the 892nd second and the
  896th. No train was lost. Why it runs those seconds sooner was not traced. On this base the count at noon is 7
  before and after.

**Not done, or not known.**
- The scissors' second hand and Tower 8 (above).
- A Ravenswood train on a Sunday can stand a minute or more at Randolph and Wells, on the Outer track, for a train on
  the Inner to clear Madison and Wells: the platform there is 136 m beyond the crossover and a six-car train (91 m)
  cannot stand between. The model's Sunday service is its weekday midday one (ASSUMED intervals and lengths; six-car
  Ravenswood trains came only in March 1951). Shorter Sunday trains would end it; lengths and intervals were left alone.
- Whether Outer Loop platforms were shut in those hours, and where North Shore passengers then boarded: not found. The
  platforms stand open.
- The crossovers' signals, and the pair of opposite hands the map draws in Lake Street west of the junction.

**Checks.** All with `tools/shot.cpp` (`CTALIST`, to which were added the day of the year, a southbound player
(`CTASOUTH`), a log of the trains near a place every 5 s (`CTANEAR`), the longest any train stood on a crossover of its
course, and the nearest a car on another track came to the player's train).
- Fifteen minutes from 8:00, from 12:00 and from 17:30 on a Tuesday, the binary of the base against this one: the same
  number of trains of every service at each hour (8:00 and 17:30: North-South 13, Ravenswood 12, Lake Street 3,
  Metropolitan 9, Kenwood 1, Stock Yards 1, Evanston Express 11, South Side 4 and 4, Wells Street Terminal 1; noon:
  North-South 7, Ravenswood 7, Lake Street 2, Metropolitan 9, Kenwood 1, Stock Yards 1, Evanston shuttle 1, South Side
  3 and 2), none on the Inner course; the nearest two cars 3.1, 3.4 and 3.1 m in both; the longest stand on a switch
  36 s, 0 s and 36 s in both (the 36 s is at s = 13,439, as before).
- Tuesday from 10 p.m., the player's train northbound and then southbound through the Loop at 6 m/s: every Ravenswood
  train past Washington Street on the Inner course (4 and 3 of them at the end; 2 more not yet come to the points);
  none stood on a crossover (0.0 s); the nearest a car on another track came to the player's train 3.3 m (the tracks
  are 3.9 m apart); none held over 100 s.
- Sunday 4 June 1950 from noon, both ways: 4 on the Inner course, 3 not yet at the points; 0.0 s on a crossover; 3.4 m;
  none held over 100 s; and 3,000 s from noon and from 6 p.m. the same.
- A meeting at each crossover rendered from above every 5 s. Lake Street, the player northbound: the Ravenswood train
  stands on the Inner track 12 m short of the points from the 545th second to the 578th while the player's train goes
  by on the Outer, then crosses behind it (585th to 595th second). Washington Street, the player southbound on the
  Outer: its train goes over the points from the 620th second to the 630th with a train on the Inner beside it; two
  Ravenswood trains cross to the Inner after it (to the 690th second, and the 700th to the 715th), the second standing
  short of the points until the first is clear.
- The Evanston line: the same two crossovers in the same places (one list of side tracks); rendered from the same
  cameras.
- Regenerated: `src/gen/branches.cpp` (1,339 of 1,341 runs the same; the map's two scissors runs gone; three new runs
  of 11 points; the Evanston line's section table longer by their points) and `src/gen/cta_paths.cpp` (as above).
  `src/gen/junctions.cpp` and `src/gen/passing.cpp` unchanged; the route and the scene were not rebuilt, and nothing
  here needs the scene built again. Both tools run again at the end give the files as committed, byte for byte.
- The quick checks, once, on the code as it stands: 242,301 checks, 0 failed (the same count as the base). The drives
  through the Loop (`segment 8 10` on both lines, `segment 0 12`) and the web build were NOT run: all testing was put
  off to the publish. What they have to pass that is new: a switch on our own northbound track in Lake Street
  (s = 10,195 to 10,232.7, trailing, from the left); an Inner Loop platform across the Inner track from the player's
  southbound train at each of five stations; and CTA trains turned onto another course. The route's own track, its
  length and every station's place are as they were.
Not driven by hand.

## The Field, One LaSalle Street, American National Bank and Bankers Buildings (0.2.62)

Four towers of LaSalle and Clark Streets, until now stacks of boxes drawn from estimates, are modelled as they stood in
June 1950: the Field Building and the One LaSalle Street Building by `src/field_onelasalle.cpp`
(`field_onelasalle_model`; the kinds `field_building` and `one_lasalle`), the American National Bank (Foreman State
National Bank) Building and the Bankers Building by `src/foreman_bankers.cpp` (`foreman_bankers_model`; `foreman`,
`bankers`). Each record in `data/skyline.json` now stands on OpenStreetMap's outline and carries a `"model"` block;
its tiers follow the model (what its ground clears, where its name board stands). The order of work was the
silhouette first: the plan and the heights from measurement, the outline checked beside photographs, and only then
the windows and the entrances.

- **The measured source: the county's lidar.** All four buildings stand, so their massing could be measured rather
  than estimated from photographs. The Illinois State Geological Survey serves Cook County's lidar surface model of
  2022 (`Elevation/IL_Cook_DSM_2022`, an image service of 1 ft cells, heights in US survey feet above NAVD88; the
  bare ground beside it as `IL_Cook_DTM_2022`). A patch round each building was taken in Web Mercator (a square
  there, so that a cell is the same size both ways), turned into the building's own frame (the street grid's east
  and south about the middle of OpenStreetMap's outline) and read as level roofs: every roof, ledge and court floor
  with its height and its extent, to about half a metre in plan and a few decimetres in height. The Loop's
  sidewalks are at 180.85 m there (the median of the ground model over each patch), and heights are given over
  that. What the lidar cannot give: anything under an overhang, the faces themselves (windows, materials), and what
  has changed since 1950 (roof plant; the masts on the Bankers Building and One North LaSalle are today's and are
  not drawn).
- **What the old records had wrong** (each was marked estimated, confidence 1 to 3). The One LaSalle Street
  Building and the American National Bank Building were drawn turned a quarter round, their long sides on Madison
  and Washington Streets (55 by 31 m and 55 by 27 m): both have their long fronts on LaSalle Street (31.3 by 53.5 m;
  34.9 by 55.6 m), and the old boxes reached over their neighbours' lots. The Bankers Building was drawn 52 by 40 m
  with a court open north to Adams Street and its west third on the Rookery's lot: it is 37.9 m on Adams Street by
  54.7 m on Clark Street, an H whose deep court opens east to Clark Street. The Field Building was drawn 50.5 m deep
  with a tower 55 by 32 m and four corner towers 24 by 18 m: it is 57.2 m deep, its tower 67.7 m long and 18 to
  22 m deep, its two wings on Adams Street 34.5 by 20.9 m.

- **The Field Building** (Graham, Anderson, Probst & White, Alfred Shaw designer; built for the estate of Marshall
  Field in three units: the LaSalle Street part 1932, the Clark Street part 1933, the tower 1934), 135 S. LaSalle
  Street: the north side of Adams Street from LaSalle to Clark Street, 290 m north of the 'L' on Van Buren Street and
  190 m east of the 'L' on Wells Street. Sources: the Commission on Chicago Landmarks' preliminary summary (1990, with
  Bob Thall's photographs; archive.org, CityOfChicagoLandmarkDesignationReports, FieldBuilding); the National
  Register's nomination of the West Loop-LaSalle Street Historic District (2013; NPGallery, reference 12001238), its
  account of the building and its photographs 8, 36 and 37 of 2012; Chicagology (skyscrapers018: the Chicago
  Tribune of 26 March 1931, 9 April 1932 and 3 January 1959, the architects' drawings, a photograph from the
  south-south-west of 1934, the land use survey's map of 1942); Wikipedia; Curt Teich's postcard no. 150 (the
  Newberry Library, on Wikimedia Commons) and photographs of 2006 to 2018 (Commons); the lidar surface; OpenStreetMap's
  outline (way 64888258, 97.7 by 57.2 m) and its building parts.
  - "The Field Building occupies half of a city block ... composed of multiple tower-like masses rising from a
    rectangular, four-story base. The central tower is deeply set back from the street facades and rises to a height
    of 42 stories, while massive towers at each corner of the building extend from the base to a height of 23
    stories. The streamlined facades are composed of limestone, with black granite at the first floor ... nearly
    identical facades on both LaSalle and Clark Streets. Each features a monumental entrance ... a five-story
    opening with a sleek, black granite surround and slender, white marble piers ... continuous piers with recessed
    windows and dark spandrels ... aluminum trim, and spandrels near the base of the building are also accented
    with fluted aluminum panels" (the nomination). "A forty-three-story, oblong, slab-like central tower flanked by
    the simple cubic forms of four twenty-two-story wings"; Condit: "a dense array of uniform vertical limestone
    bands topped by a horizontal spandrel that simply marks the outer face of the parapet at the roof" (the
    Commission). "The floor numbers go to 44, but since there is no 13th, the building actually is 43 stories high,
    up 535 feet from the sidewalk level" (the Tribune, 1959).
  - *The plan* (the lidar; the frame's middle is the tower's own axis, 0.95 m east of the outline's middle): the
    base of four storeys over the whole lot, its roof at 18.1 m; the tower in the middle, 67.7 m long east and west,
    its middle part 42.9 m long and 22.3 m deep, an end part 12.4 m long and 18.1 m deep at either end; four wings on
    the lot's corners, the two on Adams Street 34.5 by 20.9 m with a court 28.7 m wide between them over the base,
    open to Adams Street, the two on the alley 16 by 20.5 m; on LaSalle Street and on Clark Street a court 15.8 m
    wide and 15 m deep over the base between a north and a south wing, the tower's end at its back, its front the
    entrance; a north range between the two north wings, its face 4.3 m behind the alley's lot line, joined to the
    tower, with two shafts 6 by 2.6 m against the tower's north face.
  - *Heights over the sidewalk* (the lidar): the wings' walls 82.0 m (their roofs' ledges, 3.4 m wide; parapets
    about 82.9), their set-back tops 91.8; the north range 97.6, its parapet 99.1; the two shafts 152.5; the tower's
    ends stepped in 2 m at 151.8, its end parts' roofs 159.7 and parapets 160.9; its middle part's roof 161.0 and
    its parapet 164.0 m (538 ft: the Tribune's 535 ft "from the sidewalk level" is this parapet, within a metre), two
    penthouses on the roof at 163.4 and 164.1, under the parapet's line.
  - *Drawn:* the wings and the tower as piers of limestone running up unbroken with a strip of windows and dark
    spandrels set back half a metre between each two, ending under a plain band and the parapet; the bays as
    counted on the photograph of 1934 and the photographs of 2012: on the tower's long faces fourteen in the middle
    part and three in each end part, five on its ends; eleven on a south wing's Adams Street front and six on its
    LaSalle or Clark Street front; the 2nd to 4th floors with spandrels of aluminium; the ground storey of polished
    black granite with shop windows; the wings' set-back tops as plain blocks with a row of square windows (the
    photograph of 1934: one to a bay); the tower's ends above their ledges set back with a row of small square
    windows (the photograph of 2012); the two entrances, each a wall of black granite across its court and in it five
    fluted piers of white marble under a lintel cut with a zigzag, four revolving doors under their numbers and a
    screen of glass and dark fluted metal over them, the lobby lit behind, a flagpole leaning out either side; the
    base's front on Adams Street between the wings; the alley's side plain, with freight doors; two slender poles on
    the tower's roof (the postcard).
  - *After dark:* the offices' windows one by one (about a fifth of them), the shops and the two lobbies at dusk. No
    floodlighting of the building was found, and none is drawn.
  - ESTIMATED: the storeys (the ground storey 5.6 m, the 2nd to 4th floors 4.17 m each to the base's roof, then
    3.55 m: the wings' 18 storeys between 18.1 and 82.0 m; the tower's 43rd floor's ceiling at 156.55 m, the plain band
    over it to the parapet); the piers' and the windows' sizes (a strip 42 percent of a bay); the bays on the courts'
    sides, on the north wings and on the north range (by a module of about 3 m; none of these faces was found in a
    photograph); the entrance's sizes (the marble frame 10.6 m wide and 16.3 m high, from the photographs of 2006);
    the poles' heights. ASSUMED: the limestone's shade after sixteen years of the Loop's smoke (lighter than the
    towers of the 1920s beside it); the spandrels' dark gray; the shops' fronts; the freight doors on the alley; the
    two shafts' facing; the flagpoles at the entrances (photographs of 2006 to 2013) and the poles on the roof (a
    postcard of the 1930s or 1940s) standing in 1950. Zenith's FM station W51C, later WEFM, broadcast from the top
    floor from 1940 (Wikipedia): its aerial's form was not found, and the roof's western pole stands for it.
  - NOT DONE: the chamfered corners the Commission's caption speaks of (the corners are drawn square); the lobby's
    arcade; the bronze and aluminium ornament of the shop fronts; the square windows of the wings' tops as later
    photographs show them (fewer, with louvres).
  - Triangles close to and far off: 19,106 and 1,882.

- **The One LaSalle Street Building** (K. M. Vitzthum & Co. with John J. Burns, 1929-30), 1 N. LaSalle Street at the
  north-east corner of Madison Street, 150 m east of the 'L' on Wells Street and 380 m south of the 'L' on Lake Street,
  down LaSalle Street. Sources: the Commission on Chicago Landmarks' preliminary summary (1992; archive.org,
  CityOfChicagoLandmarkDesignationReports, OneNorthLasalleBuilding), with Bob Thall's photographs of the tower's
  setbacks and of the entrance; the National Register's district nomination (2013); Wikipedia; photographs of 2007
  and 2012 (Wikimedia Commons, Category:One North LaSalle: from LaSalle and Madison Streets, and the LaSalle Street
  front from below); the lidar surface; OpenStreetMap's outline (way 64888440, 31.25 by 53.46 m) and its parts.
  - "Anchored securely on a five-story base, the building, sheathed above its granite-faced first floor in Bedford
    stone, streams straight up to a height of 530 feet with a total of forty-nine stories. Above the base a recessed
    tower rises in three slab-like parts, each one successively decreasing in height as the structure soars upwards.
    The tower is flanked at the front by two projecting wings ... Tightly enclosed by narrow end bays with fluted
    corners, the piers rise in clean, unbroken lines to the tapered square of the roof top ... Within these vertical
    window bands, terra-cotta spandrels" (the Commission). "Rectangular in plan, the building is sited with its
    longer facade along LaSalle Street. Above the 5-story base, the center portion of the building is setback from
    LaSalle Street and rises to form a wide, central tower that extends beyond flanking, 24-story building wings ...
    The building's primary entrance is centered on LaSalle Street and is slightly recessed within a monumental,
    4-story opening" (the nomination). Leon Hermant's relief panels of La Salle's explorations stand at the fifth floor.
  - *The plan* (the lidar, which lies about 0.7 m east of the outline): the base of five storeys over the whole lot,
    its roof at 18.1 m; the main block over the lot but for a recess 21.7 m wide and 3.6 m deep in the middle of the
    LaSalle Street front, between two wings 16.3 and 15.4 m wide, and a court 17.1 m wide and 8.4 m deep on the east
    side; the tower's first stage 19.2 m east and west by 36.0 m, its west face the recess's back, its middle 2.4 m
    west and 0.7 m south of the lot's; the second stage 14.8 by 34.1 m; the third 12.5 by 29.7 m.
  - *Heights over the sidewalk* (the lidar): the walls on the two streets 80.2 m, the storey over them set back 3.5 m,
    to 83.2; penthouses against the tower's ends 86.4 and 87.3; the tower's stages 119.2 and 145.4 m, its roof 160.5
    (530 ft is 161.5 m, the wall's top as drawn), a penthouse on the roof to 165.5. Nineteen, thirty-one, thirty-nine
    and forty-four storeys of 3.25 m over the base's 18.1 m give those four levels to within 0.4 m: the 24th floor
    (the sources' wings), the 36th, the 44th and the 49th (the sources' height); so the stages are 12, 8 and 5
    storeys, "each one successively decreasing in height".
  - *Drawn:* the base on the two streets, each bay with a shop window in gray granite, a tall opening for the 2nd to
    4th floors in a bronze frame and a pair of small windows between carved panels at the 5th (seven bays on Madison
    Street, four to each wing on LaSalle Street: the photograph of 2012); the entrance in the middle of the LaSalle
    Street front, a recess four storeys high in a carved frame, doors under a bronze grille and ONE LA SALLE STREET
    BUILDING in bronze letters over it (Thall's photograph; the building's first name); the shaft as narrow piers
    with wide windows and dark terra cotta spandrels between, 2.41 m apart: nine strips in the recess and on up the
    tower's west face through all three stages, between solid end bays each with a column of single windows (the
    photograph from below, 2012), ten strips on Madison Street and four on each wing between solid corner bays; the
    25th storey set back; the tower's stages with their ledges, the piers' heads standing over the second stage's
    ledge and over the top (the lidar shows heads about 5 m high along the second ledge; Thall's photograph); the
    penthouse; the alley's side and the lot line in brick with punched windows.
  - *After dark:* the offices' windows one by one, the shops and the lobby at dusk; no floodlighting was found, and
    none is drawn.
  - ESTIMATED: the storey (3.25 m) and the base's division (the ground storey 5.2 m, the tall openings to 14.6 m);
    the strips' pitch (the recess's 21.7 m over nine strips) and with it the ten strips on Madison Street (nine or
    ten in the photograph) and the four on each wing; the ends' bays (five, four and three strips on the three
    stages' short faces); the entrance's size (7.6 m wide, to 14.3 m); the piers' heads. ASSUMED: the limestone's
    shade after twenty years of smoke; the east faces of the tower like its west; brick on the alley's side, on the
    lot line and in the east court, with their windows; the penthouses' walls; the shops' fronts; the roof's
    penthouse standing in 1950.
  - NOT DONE: Hermant's reliefs (plain raised panels stand for them), the entrance's ornament, the fluted corners
    and the taper of the top the Commission speaks of (the top stage is drawn upright). The lattice mast on the
    roof today is later and is not drawn.
  - Triangles close to and far off: 13,054 and 1,882.

- **The American National Bank Building** (Graham, Anderson, Probst & White, 1928-30), 33 N. LaSalle Street at the
  south-east corner of Washington Street, next north of the One LaSalle Street Building across the alley (Calhoun
  Place), 155 m east of the 'L' on Wells Street and 320 m south of the 'L' on Lake Street. Built as the Foreman State
  National Bank Building; the bank "was liquidated shortly after in 1931", and "beginning in 1933, the American
  National Bank and Trust leased space in the building and the building's name was changed to reflect this new
  tenant" (the nomination): so the record's name for 1950 stands. Sources are thin: the National Register's district
  nomination (2013), its account and its photograph 5 (LaSalle and Washington Streets, 2012); one photograph of the
  LaSalle Street front from below (2015, Wikimedia Commons, Category:33 North LaSalle); the Council on Tall Buildings
  (479 ft, 38 floors); the lidar surface; OpenStreetMap's outline (way 145625873, 34.9 by 55.6 m). The old record
  said "No dimensions or massing description found online; everything estimated", and had the building turned a
  quarter round and 15 m off.
  - "Located on a corner lot and is rectangular in plan, with its longer facade on LaSalle Street. The building has
    primary facades on both LaSalle and Washington Streets and is composed of a 38-story central tower, flanked by
    two 22-story sections. The building's five-story base is clad in gray granite and the floors above are of
    limestone with dark-colored, terra cotta spandrels. The facades are detailed with low-relief, Art Deco ornament
    and verticality is enhanced through recessed windows and spandrels between uninterrupted piers. The building's
    main entrance is located on LaSalle Street and is marked with a monumental, four-story entrance surround ...
    Alterations are limited to window replacement" (the nomination).
  - *The plan* (the lidar, which lies about 0.7 m east of the outline): the main block 28.25 m on Washington Street
    by the lot's whole 55.6 m on LaSalle Street; on the lot's east 6.6 m nothing stands over the base (roofs at 17.4
    and 24.5 m); a light court on the main block's east side, 6 by 13.5 m, its floor at 38.4 m; the tower over the
    middle of the LaSalle Street front and a metre behind it, 17.6 m east and west by 25.2 m, its middle 1 m north of
    the lot's, with a top stage set in 1.1 to 1.9 m; a shoulder 8.9 by 4.9 m against the tower's north face and one
    8 by 3.2 m, with a lower step 2 m deep, against its south face.
  - *Heights over the sidewalk* (the lidar): the main block's roofs on the two streets 81.0 m; behind them two
    storeys more, set back 3.5 to 6 m from LaSalle Street and 6.5 m from Washington Street, to 88.6 (84.9 round the
    court); the north shoulder 130.5, the south 134.8 and 128; the tower's ledge 141.5; its top stage 145.6 to 146.3
    (479 ft is 146.0 m).
  - *Drawn:* the base of gray granite, each bay with a window in the ground storey, a tall opening for the 2nd to 4th
    floors between fluted piers with dark bronze frames, and a pair of square windows at the 5th (the nomination's
    photograph 5); the entrance under the tower, an opening four storeys high in a carved surround with a bronze
    grille over the doors; on LaSalle Street the north section's five strips of windows with dark spandrels, the
    tower's face (at either end two columns of single windows in solid stone, six strips between) and the south
    section's six, as the photograph of 2015 shows them; ten strips on Washington Street; the tower rising a metre
    behind the front from the 22nd floor's roof to a parapet over its ledge, its top stage with tall narrow openings;
    the two shoulders; the set-back storeys; brick with punched windows on the alley's side, the east side and in
    the court.
  - *After dark:* the offices' windows one by one, the banking floors' and the lobby's at dusk; no floodlighting was
    found, and none is drawn.
  - ESTIMATED: the storeys (the base 18.8 m: the ground storey 5.2 m, the tall openings to 15.2; then 3.66 m, 17 of
    them to the 22nd floor's roof at 81.0 and 33 to the 38th floor's ceiling at 139.6 under the ledge: fitted to the
    sources' storey counts and the lidar's levels, not counted); the bays on Washington Street and on the tower's
    north, south and east faces; the base's bays (three, the entrance between two pairs, four on LaSalle Street; six
    on Washington Street) and the entrance's size; whether the tower's face stands back a metre below the 22nd
    floor too (drawn flush there: the lidar sees only its top); the top stage's openings. ASSUMED: the limestone's
    shade after twenty years of smoke; the granite's gray; brick on the alley's side, the east side, the court and
    the base's east end, with their windows; the set-back storeys' walls.
  - NOT DONE: the low-relief ornament, the crowns of the two sections (the photograph shows their top two storeys
    with tall openings and carving; a plain band stands for them), the bank's name or signs (none was found for
    1950), the banking hall. No photograph of about 1950 was found: the confidence is 3.
  - Triangles close to and far off: 9,360 and 1,292.

- **The Bankers Building** (Burnham Brothers, 1927; today the Clark Adams Building), 105 W. Adams Street: the west
  side of Clark Street from Adams Street to Quincy Street, with an alley between it and the Rookery; 250 m north of
  the 'L' on Van Buren Street, up Clark Street, and 215 m east of the 'L' on Wells Street. Sources: the National
  Register's district nomination (2013), its account and its photograph 37 (2012, from the Federal Plaza); the
  Council on Tall Buildings (476 ft to the top of the architecture, the top floor 456 ft, 41 floors); the Newberry
  Library's postcard no. 314 of the 1920s (from the north-east) and Curt Teich's no. 136, a bird's-eye view from the
  Board of Trade of the 1930s or 1940s (from the south-west), both on Wikimedia Commons; photographs of 2013 to 2022
  (Commons, Category:Clark Adams Building: the Clark Street side from the Federal Plaza, the top, the entrance from
  below); the lidar surface; OpenStreetMap's outline (way 73711002, 37.85 by 54.65 m) and West Quincy Street's
  centre line 6 m south of it. The Commission on Chicago Landmarks' preliminary summary was not read (the city's
  site refuses automated requests).
  - "Located on a corner lot, the building has primary facades on both Clark and Adams Streets, with the building's
    main entrance on Clark Street. The building is 41 stories overall and is composed of stepped massing. Above the
    four-story base, the building is H-shaped in plan presenting a deeper U shape to the Clark Street facade and a
    shallower light court above the seventh floor along the alley. This U extension terminates at the 23rd floor and
    the center shaft extends another 18 stories creating a dramatic tower. The building's base is of cast stone set
    on a granite bulkhead. The stone extends to the fifth floor where the building transitions to brick cladding.
    Recessed spandrels accentuate the building's verticality ... detail at the fifth floor cornice line and at the
    pediment above the fourth floor where the deep light court begins ... Exterior alterations include: remodeled
    storefronts, typically within original openings; window alterations; and air conditioning units cut into walls
    ... Replacement brick at repairs is lighter, presumably intended to match the original brick, which is now
    heavily soiled" (the nomination).
  - *The plan* (the lidar, which lies about 0.7 m east of the outline): the base of four storeys over the whole lot;
    over it an H, a block along Adams Street and one along Quincy Street, each the lot's whole width and about 17 m
    deep, joined by a middle range; between the blocks on Clark Street a court 20.9 m wide and 12 m deep over the
    base, and on the alley a court 5.7 m deep over the 7th floor; the tower over the middle range, its shaft 13.9 m
    east and west by 39.2 m, its long axis north and south; the tower's two ends stop at the 36th floor, each with
    a penthouse 6 m wide, and its middle part, 10.2 by 21.4 m, goes on to the 41st.
  - *Heights over the sidewalk* (the lidar): the base's roof in the Clark Street court 16.5 m; the alley court's floor
    26.0 to 26.6; the H's roofs 80.4 (the 23rd floor), the middle range's 84.0, penthouses on them to 85 and 87; the
    tower's ends 124.5, their penthouses 128.0; the middle part's roof 141.5, the highest point 145.8 (476 ft is
    145.1 m). Nineteen, thirty-two and thirty-seven storeys of 3.363 m over the base give 80.4, 124.1 and 140.9 m:
    the 23rd, the 36th and the 41st floors.
  - *Drawn:* the base on the three streets in cast stone on a dark granite bulkhead, each bay with a shop window and
    a pair of windows to the 2nd, 3rd and 4th floors, a cornice over the fourth, the fifth floor in stone under its
    own cornice line; the main entrance in the middle of the Clark Street court's base, a doorway in black granite
    with a granite panel over it (a photograph of 2013 from the door: the panel carries the name and MCMXXVII) and
    the pediment over the fourth floor; the blocks in buff brick, a pair of windows to the bay between piers running
    up unbroken, with cream sills and darker recessed spandrels: three bays on each block's Clark Street end between
    broad corner piers (the photographs of 2012 and 2014), seven on Adams Street and on Quincy Street; the tower's
    long faces with fourteen columns of single windows, three to each end and eight between (the photograph of
    2014), its east face carried down into the court; the middle part's long faces with the eight middle columns
    going on as four columns of single windows between two broad corner piers, in each of those a pair of windows
    to four storeys and a small square light over them (the same photograph); a terra cotta band, a parapet and a
    row of finials on the blocks, on the tower's ends at the 36th floor and on its top (the two postcards show
    Gothic crestings with pinnacles there; the photographs of 2012 on show plain parapets); the penthouses; the
    alley's side and its court in darker brick with single windows.
  - *After dark:* the offices' windows one by one, the shops and the lobby at dusk; no floodlighting was found, and
    none is drawn.
  - ESTIMATED: the storey (3.363 m) and the base's division (the ground storey 5.0 m, three storeys to 16.5 m); the
    seven bays on Adams Street (the postcard does not let them be counted surely); the courts' sides (four
    columns); the pediment's and the entrance's sizes; the finials' form and height (1.2 to 1.8 m; 476 ft is taken
    to their tops). ASSUMED: the crestings still standing in June 1950 (no dated photograph between the linen
    postcard and 2012 was found); the brick's shade after twenty-three years of smoke, between the postcard's buff
    and today's near black; Quincy Street's front like Adams Street's (it is seen only edge on); the tower's west
    face like its east, its ends with five columns and the top stage's ends with three; the alley's side; the
    shops' fronts; the name on the entrance's panel in 1950 (drawn bare); the penthouses standing in 1950.
  - NOT DONE: the crestings' real form (pinnacles, corner turrets and traceried top storeys in the postcards), the
    carved panels and relief spandrels of the base, the blocks' two top storeys with their taller frames, the
    Burlington Railroad's ticket office at the corner (the nomination: there in 1940; no picture found). The
    lattice mast on the roof today is later and is not drawn.
  - Triangles close to and far off: 13,718 and 1,937.

### What the next making of the scene does about these four (added at the merge)

The old records of the One LaSalle Street and American National Bank Buildings lay a quarter turn round and the
Bankers Building's reached over the Rookery's lot, so their ground kept ordinary buildings out of lots that are not
theirs. With the records right, the next making of the scene lets those lots fill again: the Rookery, 111 West
Washington and 120 West Madison come back, and a stray block inside the American National Bank's LaSalle Street
front goes. One outline that would come back is not of 1950: St. Peter's Church at 110 West Madison Street was
finished in 1953. It is named in `BUILDINGS_NOT_IN_1950` in `tools/build_scene.py` (the only outline of that name
in the extracts), so its lot stays open ground. What stood there in June 1950 is not established.

## The Civic Opera Building, the Morrison Hotel, the Mather Tower and the American Furniture Mart (0.2.62)

Four more of the tall buildings of June 1950, until now stacks of boxes, are modelled as they stood: the Civic Opera
Building and the Morrison Hotel by `src/opera_morrison.cpp` (`opera_morrison_model`; the kinds `civic_opera` and
`morrison`), the Mather Tower and the American Furniture Mart by `src/mather_furniture.cpp` (`mather_furniture_model`;
`mather` and `furniture_mart`). Their records in `data/skyline.json` carry a `"model"` block and tiers that follow the
models (what their ground clears). For the three that stand, the masses and every height are measured on Cook County's
lidar surface model of 2022 (Illinois State Geological Survey, `IL_Cook_DSM_2022`, 1 ft cells, read in each building's
own frame over the sidewalk's level from `IL_Cook_DTM_2022`), the Mather Tower's thin octagon excepted (the surveys
smear it; it is measured on a photograph of 1928); the survey shows the buildings as they are now, so what differed in
1950 is from period photographs and named below. The Morrison Hotel is gone and nothing of it is measured. Far off (beyond the near skyline's 4.5 km) each is its
masses and a pane to every three storeys of a bay, no ornament.

- **The Civic Opera Building** (Graham, Anderson, Probst & White, 1927-29; opened 4 November 1929; the Kemper Insurance
  Building from the end of 1948), 20 North Wacker Drive: the block between Wacker Drive (the old Market Street), Madison
  Street, Washington Street and the river, 470 m west of the 'L' on Wells Street. Triangles close to and far off: 29,307
  and 3,504. Sources: the Chicago Tribune of 20 November 1926, 4 and 16 January 1928, 4 November 1929 and 10 January 1959,
  the longitudinal section of 1929 and the photographs of 6 September 1929, of the river front in 1929, of the Madison
  Street bridge about 1930, of the Market Street stub in 1934 and of the building with the Kemper sign (Chicagology,
  skyscrapers014); the lidar survey; the county's orthophotograph of 2018 (`IL_Cook_2018`); OpenStreetMap's outline (way
  124865443); photographs of 1968 and 2006-2021 and a postcard of about 1930 (Wikimedia Commons, Category:Civic Opera
  Building (Chicago, Illinois)); Television Digest's directory of 1949 (lantern.mediahist.org) and WMAQ-TV's booklet of
  1968 (richsamuels.com); Wikipedia's "Civic Opera Building" and "Civic Opera House".
  - "Rising 270 feet from the ground level will be the main body of the edifice, 21 stories high. It will have a frontage
    of 400 feet on Wacker drive, 190 feet on Madison street, and 150 feet on Washington boulevard ... The additional 21
    stories of the central tower, of which the base dimensions will be 240 feet by 70 feet, will rise to a height of 550
    feet ... The building will be U-shaped ... An impressive colonnade will extend along the entire 400 feet of Wacker
    drive frontage. Entrance to the opera house will be through a south end of the colonnade, entrance to the small
    theater through the north end" (Tribune, 16 January 1928). "Counting the three floors under the peak roof, the
    building rises to a height of 45 stories. Its exterior is largely Indiana limestone ... There are two TV transmitter
    towers - NBC and ABC - on the roof ... The seating portion of the theater goes up seven floors and the stage 13
    stories" (Tribune, 10 January 1959).
  - *The plan and the heights* (the lidar survey; over the Wacker Drive sidewalk, 182.7 m above the sea): 120.6 m along
    Wacker Drive, 56.5 m on Madison Street, 45.5 m on Washington Street, the river wall a broken line askew to the grid;
    the colonnade 111 m long and 5.6 m deep, its roof 11.3 m, its end pavilions 13.8 m; the slab on Wacker Drive 19.9 m
    deep, its roof 85.2 m (279 ft); a wing 20.4 m wide at either end, its attic 88.2 m; the tower 58.4 m long, flush with
    the Wacker Drive wall, its parapet 154.5 m, a shoulder of 13.4 by 6.7 m at either end to 140.4 m, the middle 17 m of
    its river face standing 1.2 m forward and rising to an arched head at 165.8 m; an attic set back behind the parapet
    to 160.5 m; the hipped roof's ridge, north and south, 40 m long at 168.9 m (the cited 555 ft is 169.2 m). Between
    the wings the opera house: the auditorium's roof 29.5 m, the stage house 54.0 m, the scenery floors north of it
    49.0 m, the block along the river south of the stage 47.2 m, a lower bay beside either wing 39.8 m. The photographs
    of 1929 and of the 1950s show the same masses; no later change of them was found (the Lyric Opera's works of 1993-96
    were inside).
  - *Drawn:* the colonnade (eighteen bays of columns between two pavilions with segmental pediments, THE CIVIC OPERA
    HOUSE on the south one and THE CIVIC THEATRE on the north, a lantern hung in each bay, the lobbies' glass behind);
    the base of three storeys on the other fronts (a tall opening under a pediment in each bay, a wreath over it, the
    balconies' band, the fourth storey between two belts); the shaft in bays of paired windows between piers that run
    up unbroken; the wings' top three storeys in tall openings between the piers and the attic over them, the piers
    ending as finials; on Wacker Drive under the tower eleven bays whose fifth to ninth storeys have spandrels of dark
    metal under a carved head; the tower's faces, its flanks' top three storeys in tall arched openings with a round
    window over each, the parapet's finials, the shoulders; the river wall, blank to the balconies' band at 25 m, five
    tall windows either side of the stage house's front (an arched window over a balcony, a curved head) and the name
    carved in it; the rear walls over the opera house's roofs; the attic, the gray hipped roof with copper gutters; the
    two television masts on the ridge with a red lamp each; the letters KEMPER INSURANCE over the river front.
  - *June 1950.* Lumbermens Mutual Casualty, of the Kemper group, bought the building on 30 November 1948 and renamed it.
    WENR-TV (ABC, channel 7) had its studio and transmitter in the building from 17 September 1948, its antenna 670 ft
    above the ground; WNBQ (NBC, channel 5) its transmitter there from 9 October 1948, 625 ft (Television Digest, 1949):
    the two masts are drawn with their antennas centred at those heights (204.2 and 190.5 m). The sign is drawn from a
    photograph that shows the masts (so later than autumn 1948) and was published with the Tribune's article of 10
    January 1959; Wikipedia has the sign "during the 1950s and 1960s". `O_KEMPER_SIGN` in the source turns it off.
  - *After dark:* the colonnade's lanterns and the lobbies from dusk ("light will flash from the fifty-five massive
    lanterns and lamps which sway and gleam along the 365 feet of the colonnade", Tribune, 4 November 1929), the offices
    one by one (about a fifth), a red lamp on each mast. No floodlighting was found, and none is drawn; the sign is not
    lit (no source for its lighting).
  - ESTIMATED: the storeys' heights (the base 14.6 m, the fourth storey to 18.3 m, fifteen of 3.66 m, the wings' arcade
    to 84.4 m; the tower's 3.647 m) from the photograph of 6 September 1929; the bays (nine on Madison Street and five
    on each wing's Wacker Drive end counted on the photographs; fifteen between on Wacker Drive; seven on Washington
    Street; two wide bays on the wings' river ends); the river wall's levels (the balconies 25.5 m, the tall windows to
    45.4 m); the masts' forms (poles with a superturnstile's bays) and which stood at which end of the ridge; the sign's
    size.
  - ASSUMED: the Wacker Drive face of the tower's middle (five even bays; the flanks' tall openings are on the
    photograph of 2015); the wings' and the slab's inner faces and the rear walls of buff brick over the opera house's
    roofs; the roof's gray unchanged since 1950 (its covering not found); the limestone's soot (the colour photograph
    of 1968); the sign in place by June 1950; the lanterns in use in 1950; the mast lamps; the name carved on the river
    wall as original.
  - *Position and the scene.* The record stood 5 m from the outline's middle; it now stands on it (41.8825595,
    -87.6374793), the grid turned 1.1 degrees. Its ground tiers follow the plan (the slab, the colonnade, the two wings,
    the opera house). The scene draws the river's east bank a few metres west of the river wall, which in truth stands
    in the water; the river's outline is the scene's, not changed here.

- **The Morrison Hotel** (Marshall & Fox, from 1913; the tower section Holabird & Roche, 1925; a fourth section 1930-31;
  razed 1965 for the First National Bank's tower), the south-east corner of Clark and Madison Streets, 260 m east of the
  'L' on Wells Street. Triangles close to and far off: 24,510 and 2,206. Nothing of it stands and no measured plan was
  found, so nothing here is measured on the building. Sources: the Chicago Examiner of 29 October 1911, the Inter Ocean
  of 10 April 1913, the Chicago Tribune of 20 March 1928, 12 January 1940 (with a map of the hotel's four sections), 9
  April 1953 and 3 January 1965, a photograph of 1925 from the north-west and one of about 1960 from the north-east
  (Chicagology, skyscrapers035); postcards of about 1930 and one dated 1941 (Curt Teich, the Newberry Library's collection through
  CARLI) and a colour postcard of about 1950 (Chicago YIMBY's article on the hotel); the county's air photograph of 1938
  (`cook1938`); OpenStreetMap's centre lines of Clark and Madison Streets; Wikipedia's "Morrison Hotel (Chicago)".
  - "The first section of 21 stories was erected in 1911 ... located at 71 to 79 West Madison. The second section ... was
    built a few years later, at the southeast corner of Madison and Clark. This was followed, in 1925, by the third or
    tower section, of 42 stories, with 860 rooms, fronting at 15 to 29 South Clark. The fourth section, of 450 rooms,
    located at 67 West Madison, was built in 1930 ... [it] was sliced off the building in 1937 to become the Hotel
    Chicagoan. All openings between this and the adjoining units were bricked up" (Tribune, 12 January 1940; the First
    National Bank bought the Chicagoan in April 1953 and it was joined to the Morrison again: in June 1950 the east
    quarter of the block was another hotel in the same walls). "The first two floors will be of white Vermont granite.
    The nineteen stories remaining will be of red brick and white terra cotta" (Inter Ocean, 10 April 1913).
  - *The plan* is the Tribune's map, which is drawn to scale (the first section's "67 1/2 by 190 foot plot" fits it both
    ways): the corner section 28.5 m on Madison Street by 29.9 m on Clark Street, the tower section 28.5 by 34.9 m south
    of it, the first section 20.6 m wide and 57.9 m deep to the alley, the fourth 18.8 m wide; 67.9 m on Madison Street
    and 64.8 m on Clark Street in all, laid on the two streets' lines (each street 80 ft wide about OpenStreetMap's
    centre line), the grid turned 1.15 degrees. The air photograph of 1938 shows the same arrangement: one block at the
    corner, a light court open to the alley between the rear wings of the first and fourth sections, the tower over the
    south end of the Clark Street front.
  - *The tower* stands over the Clark Street front of its section, its west face the front's own (the photograph of
    1925, the postcard of about 1950) and its north face about on the line between the second and third sections; 526 ft
    (160.3 m) is the height cited, without a first source, and 45 or 46 storeys (the Tribune says 42).
  - *Drawn:* the two street fronts under one cornice (shops, a storey of tall round-arched windows in rusticated stone,
    a storey between two white bands, fourteen storeys of paired windows in the brick, a storey between bands, three
    more, the frieze and cornice; ten bays on Madison Street as the photograph of about 1960 shows, nine on Clark
    Street), the entrance's canopy on Madison Street and one on Clark Street; the rear wings, the court with its low
    roof and skylight, the east wall blank where the Hartford Building stood against it; the tower's four faces ribbed
    with brick piers, its corners cut back for the top five storeys, the band at its head, the top stage set in with
    tall windows between terra cotta piers, the penthouse and two flagpoles; the blade sign MORRISON at the corner.
  - *June 1950.* The roof sign HOTEL MORRISON of the 1925 photograph and the cards of about 1930 is not on the card the
    Newberry Library dates 1941 nor on any later picture, and is not drawn; the tall sign MORRISON HOTEL on the tower's north face is on the photograph of about 1960 only
    (the hotel was sold and renovated in 1952) and is not drawn; the blade sign at the corner, blue-green with yellow
    letters, is on the colour postcard of about 1950 (its cars are of 1949-50) and is drawn. `M_CORNER_SIGN` in the
    source turns it off.
  - *After dark:* the rooms' windows one by one, the shops and the canopies' lamps. No floodlighting and no lit sign
    was found in any source; the blade sign is drawn unlit.
  - ESTIMATED: every height but the cited top (the ground storey 6 m, the arched storey to 14.5 m, the third to 19 m,
    3.1 m a storey above, the main cornice 77 m, the tower's band 143.1 m, its top stage 155.5 m: storeys counted on the
    photograph of about 1960, give or take 4 m); the tower's plan (21 m east and west by 27.2 m, from three and four bays
    on the photographs and about 23 m east and west on the air photograph, in which tall buildings lean: give or take
    3 m); the position on the ground (give or take 3 m); the brick's and terra cotta's shades under the soot of 1950.
  - ASSUMED: the rear and court walls (common brick, plain windows) and the windows of the east wall above the Hartford
    Building's roof; the roof houses' places; the share of rooms lit (42 in 100); the blade sign in place in June 1950.
  - *Not drawn:* a tall thin chimney that shows behind the roofs on the photograph of about 1960 (whose it was, and
    where it stood, was not found).
  - *Position and the scene.* The record's plan was a guess (confidence 1, "No plan dimensions found"): a block of 36
    by 40 m with a bar along Madison Street and a slender square tower of 18 m stepping to 13 and 8 m. It is now the
    whole plan, centred on it (41.8815826, -87.6303054), the tower a slab of 21 by 27 m with a flat top; its ground
    tiers are the sections, the wings and the court. The scene's stand-in buildings east and south of it (the Hartford Building's site and the
    First National Bank's) are the scene's own and are not changed here.

- **The Mather Tower** (Herbert Hugh Riddle, 1926-28; "The Lincoln Tower" on a postcard of the 1940s), 75 East Wacker
  Drive, 70 m east of the 'L' on Wabash Avenue and some 250 m north of its curve into Lake Street. Triangles close to and far
  off: 6,671 and 1,244. Sources: the Chicago Tribune of 18 July 1926 and an advertisement of 11 February 1928, the Chicago
  Architectural Photographing Company's photograph of 1928 from across the river and Kaufmann & Fabry's of 1929
  (Chicagology, skyscrapers031); a photograph of 1950 from the north-east, one of Michigan Avenue of 20 June 1945 and the
  Curt Teich postcards "The Lincoln Tower, 75 East Wacker Drive" and "Wacker Drive at Night" (Wikimedia Commons,
  Category:Mather Tower; the Newberry Library's NBY 417188 and 415585); the county's lidar surface models of 2008, 2018
  and 2022 and its orthophotograph of 2018; OpenStreetMap's outline (way 147399564); Wikipedia's "Mather Tower".
  - "It will soar skywards 519 feet above the boulevard level ... the architecture will be along Gothic lines and the
    exterior will be of semi-glazed terra cotta. The building above the twenty-fifth floor will be octagonal in shape.
    There'll be forty-two stories, surmounted by an observatory. Mr. Mather recently bought the Wacker drive site,
    65x100" (Tribune, 18 July 1926). "In 2000 the 4-story 'cupola' at the top of the building was demolished ... In
    November 2002 ... a helicopter lifted the steel framework for a new cupola" (Wikipedia): today's top is a copy, and
    the model's top is the photograph's of 1928, which the photographs of 1945 and 1950 show still in place.
  - *The plan and the heights.* The lot lies askew to the grid, its 20.4 m front along Wacker Drive 55.3 degrees north
    of east and 30.7 m deep (the outline; the lidar's walls fit it within half a metre), so the record's `grid_deg` is
    55.3 and its ground tiers are squares along the lot's length. The box's roof is 83 m over the drive's sidewalk (lidar:
    82.4 to 84.1 m), the full height 26.85 m deep, with two narrow steps at the rear (53.2 and 29.1 m). The octagon's
    flats are parallel to the walls (the orthophotograph) and its middle is on the box's axis 1.5 m toward the front.
    The lidar smears so thin a tower (the survey of 2022 has a hole in it; those of 2008 and 2018 reach 155.5 and
    156.0 m and miss the lantern), so the stages are measured on the photograph of 1928, scaled by the front's width
    and the cited 521 ft (0.171 m a pixel): 15.3 m across the flats to 106.5 m, 14.0 m to 127 m, 12.3 m to 139 m, 11.0 m
    to 145.8 m, the open belvedere 8.8 m to 153 m, the lantern 2.9 m (the cited 9.5 ft) from 155.4 m to the tip at
    158.8 m. The lidar's widths at 100, 110-120, 130, 140 and 145 m (14.5-15.0, 13.0-14.2, 12.5-12.8, 11.0-11.5 and
    9.2-10.2 m) agree. The references' "41 ft" at the octagon's foot fits the third stage, not the foot.
  - *Drawn:* the front's five bays (three wide ones of three windows between two narrow ones), the piers unbroken from
    the base to the crown, the shop windows and the entrance, the dark ornamented spandrels of the third to sixth
    storeys and the band over them, the crown of pointed openings two storeys high with a pinnacle on every pier, round
    the front and both flanks; the flanks plain with a column of windows next the front; the rear wall and its two
    steps; the octagon's foot with a stout pinnacle on each corner, its stages of three and then two windows to a face
    between corner piers with a finial at each setback, the tall traceried windows of the fourth stage, the open
    belvedere, the steep roof, the lantern and its cap.
  - *June 1950.* The tower stood clear on both sides: a parking lot and a low building between it and the London
    Guarantee Building (the photograph of 1950; a hotel addition of 2016 fills it now) and low old buildings to the
    south-west (the Executive House of 1958 now). No sign, flag or aerial is on any picture and none is drawn.
  - *After dark:* the offices' windows one by one. The night postcard of about 1930 paints the tower white with a light
    on its top; nothing of about 1950 shows floodlighting or a beacon, so none is drawn.
  - ESTIMATED: the octagon's widths (give or take 1 m) and levels (2 m); the storeys (the base 8.1 m, four of 3.9 m,
    eighteen of 3.3 m); the crown's height (86.6 m) and its pinnacles; the terra cotta's shade.
  - ASSUMED: the flanks beyond the column of windows next the front (plain, one more column toward the rear; no
    photograph of a whole flank or of the rear was found, and these are the sides the 'L' looks at); the rear steps as
    the survey of 2022 shows them; the roof's dark colour.
  - *Position and the scene.* The record's boxes stood square to the compass; the model is turned to the drive and
    stands on the outline's middle (41.8876141, -87.6254422), 2 m from the old point. The scene draws the London
    Guarantee Building next door as a plain box that reaches to within a few metres of the tower (today's outline with
    the addition of 2016); it is the scene's own and is not changed here.

- **The American Furniture Mart** (the east part Henry Raeder with Nimmons and Dunning, 1923-24; the west part and the
  tower George C. Nimmons & Co. and N. Max Dunning, 1925-26), 666 Lake Shore Drive (680 since 1988): the whole block
  between Lake Shore Drive, Erie Street, Huron Street and McClurg Court, 1.25 km east of the line, far outside where the
  other models stand. Triangles close to and far off: 17,031 and 1,695. Sources: the National Hotel Reporter of 27 June
  1923, the Chicago Tribune of 8 February 1925 with the architects' view of the tower, Bishop and Gilbert's "Chicago's
  Accomplishments and Leaders" (1932) and a photograph of 1924 (Chicagology, skyscrapers001); photographs of the McClurg
  Court front of 1938 and 2010 (Wikimedia Commons, Category:680 North Lake Shore Drive); the county's lidar survey of
  2022 and its photograph from the air of 1938; OpenStreetMap's outline (way 151989532); Wikipedia's "680 North Lake
  Shore Drive".
  - "George C. Nimmons Co. and N. Max Dunning were associate architects of the above 472 foot tower annex to the big
    American Furniture Mart, which when completed will cover the entire block bounded by Lake Shore drive, Erie, Huron,
    and McClurg court. The tower will face west on McClurg ... The part now built is sixteen stories" (Tribune, 8
    February 1925). "Its seventeen stories surmounted by a 474-foot tower ... In ground area 500 by 200 feet" (Bishop and
    Gilbert, 1932).
  - *The plan and the heights* (the lidar survey; over the street, 180.5 m above the sea): 167.7 m from the west wall to
    the east tip and 65.6 m from Huron Street's wall to Erie Street's; the east end askew along Lake Shore Drive, so
    that the Huron Street front is 136.5 m long and the Erie Street front 167.7 m (already so on the photograph of
    1938); the east part's roof 64.7 m (sixteen storeys), the west part's, 25.3 m long, 80.5 m (twenty); the tower in
    the middle of the west front, about 16.6 m square, its eaves 120.8 m, the top of its lantern 144.8 m (the cited
    474 ft is 144.5 m). The record's point was 30 m south and 19 m west of the block's middle and its tower stood 50 m
    in from the west front; the record now stands on the block's middle (41.8946683, -87.6166644), the grid turned 0.9
    degrees, and its ground tiers are the two parts and three steps for the askew end.
  - *Drawn:* the fronts in bays of paired windows between piers, a stone base of two storeys, a belt under the top three
    storeys and a parapet; the west part darker than the east; the McClurg Court front with a corner pavilion at
    either end (its top three storeys in terra cotta under a little gable), two bays, the tower, and the Gothic porch at
    the tower's foot; the tower's shaft in three bays, its belfry of three tall windows under traceried heads to a
    face, a turret with a spirelet on each corner, the steep roof with a dormer to each face, the lantern and its dome;
    the east part's roof houses and the house behind the tower.
  - *June 1950.* Nothing was found that changed the outside between 1950 and the lidar survey but the roof's paint.
    The tower's roof is drawn blue with gilt hips and a gilt dome ("blue and gold tower", Tribune, 1925; so today).
  - *After dark:* the showrooms' windows, few of them lit. No floodlighting or sign was found and none is drawn.
  - ESTIMATED: the storeys (a base of 9 m, 3.98 m a storey); the numbers of bays (18 on Huron Street, 23 on Erie
    Street and 12 on the drive for the east part, 4 on each street for the west, from bays of 6.1 m); the tower's
    width on the front (17.6 m: 16.6 m on the lidar, nearer 18 m on the photograph of 2010) and its levels between
    the roof, the eaves and the top; the brick's shades.
  - ASSUMED: the roof's blue and gold in 1950 as built (no colour picture of about 1950 was found); the east part's
    three fronts alike (the photograph of 1924 shows two); the low roof houses as the survey has them; a tenth of the
    windows able to light. Not drawn: the fire escapes of the photograph of 1924, and the letters on a frame at the
    thirteenth storey that it shows (nothing of about 1950 has them).
  - *The scene there.* The scene has ground and ordinary buildings round the block but no streets (Erie and Huron
    Streets, McClurg Court and Lake Shore Drive are not drawn there), and its lake's edge lies some 150 m east of the
    building's east end, where in 1950 the drive and the shore lay just beyond it; these are the scene's and are not
    changed here. From the 'L' the tower shows over the roofs from about Grand Avenue, 1.6 km off.

## Tower 18 itself: the tower of 1950 from photographs, its room seen through clear glass and lit after dark (0.2.62)

The owner: "give the new tower 18 clear glass and lighted interior as appropriate. make it a detailed model."

- **What was wrong.** The tower put up with the junction (the section above) was a stand-in: a green box of 3.4 m by
  4.6 m with cream trim, 5.3 m to its eaves, eight dark panes for windows, a ramp for a stair up its east wall, and
  dark at night. Gone through against the photographs, its size, its colours and its stair were all those of other
  years or of none: the tower was 1.3 m longer, had a bay toward the Wells Street track, was painted dark all over
  in 1950 (the green and cream is 1964's), and its stair ran east from the south-east corner (the one along the east
  wall was built about 1960).
- **Sources.** chicago-l.org, Tower 18: the text, the captions, and Peter Christy's photographs from inside the
  tower in 1962 with his notes. Photographs of the tower, none of them committed: about 1900 (as built: square); the
  CTA's view from the Randolph and Wells transfer bridge of the 1920s or 1930s; 16 August 1950 from Clark and Lake
  (the Krambles-Peterson Archive; the tower's north-east corner at the edge of the frame); Robert Selle's of 22 June
  1953 from the Randolph and Wells platform (the Wien-Criss Archive, on thetrolleydodger.com), THE NEAREST DATED CLEAR
  VIEW, which the model follows; the CTA's of the early 1950s; an undated view of the tower in its dark paint with a
  ladder against the south wall and a man sitting in the window; a colour slide of the 1950s with an Electroliner
  passing; a close view of about 1960; colour views of January and April 1964; a square-on view of the west side of
  1969 beside the new tower. The county's air photograph of 1938 shows a blur four pixels across there.
- **The outline** (`src/tower18.cpp`, new). A frame building of two storeys, long north to south, under a hipped
  roof whose ridge runs north and south.
  - ESTIMATED from the photographs: 3.2 m wide (the ladder's rungs, a foot apart, give 120 px to the metre where the
    south wall is 387 px wide); 5.9 m long (the 1969 view: 890 px against 375 px for the 2.5 m from the upper floor
    to the eaves); 3.05 m to the upper floor; a band 0.78 m deep between the storeys, a moulding at its foot and the
    sill course at its top; 5.55 m to the eaves; the eaves 0.65 m out all round with a moulded gutter; above it a
    skirt 0.47 m wide of flatter pitch, a step, and the upper roof to a ridge 1.4 m above the eaves; standing-seam
    metal; an iron stovepipe with a cap by the south end of the ridge, a small vent and (in the 1950 view) a thin
    tall pipe toward the north end.
  - South side (1953): one wide window of two sashes, each of two lights, with a pipe rail across it on two braced
    brackets; below, the two windows of the 1930s boarded over with horizontal boards in a frame (buff in the colour
    slide); a notice; a round gong on the band; a low lean-to shed and two ash cans at its foot; a gooseneck lamp
    under the eaves at each corner, the south-west one a wide dish; a downspout at the south-east corner.
  - West side (1953, about 1960, 1969): a canted bay on the upper floor, 2.85 m wide and 0.5 m out, on brackets,
    its windows set high (the sill 1.3 m above the floor); a window north of it; over them a canvas awning with a
    scalloped edge, hung under the eaves from over the north window to 0.75 m beyond the bay; below, two sash
    windows and an iron pipe up the wall.
  - East side: the door at the head of the stair, at the south end, glazed in its upper half; two windows north of
    it. ESTIMATED (the 1950 view shows two light patches; in 1962 the door was near the middle).
  - North side: a wide window of three sashes. ASSUMED: no view of that side was found before 1962, when Christy
    photographed a wide window there from inside.
  - The stair (the 1930s, 1953, the dark view, the colour slide): a landing at the door, a steep flight of eleven
    risers down to the east, a lower landing 0.95 m up, five risers down to the south, pipe rails, boarded in
    underneath. ESTIMATED measures.
  - Colours: in the colour slide the walls, trim, band and stair are one very dark colour, near black, and the roof
    grey; in 1953 every part is dark but the boarded panel. Drawn a dark olive green (ASSUMED hue; the trim a shade
    lighter than the walls so that boards and mouldings read where no sun falls), grey roof, buff panel. The awning's
    colour is ASSUMED (a faded green; it is striped in 1953 and green in 1964).
- **The room** (the upper floor, 3.0 m by 5.7 m, its ceiling at 2.4 m), all of it lamplit surfaces after dark:
  - two Union Switch & Signal Model 14 electro-pneumatic machines: of 11 levers for the junction and of 7 levers
    for the crossovers in Lake Street at LaSalle Street and in Wells Street south of Randolph Street (the text, from
    Kendrick Bisset, the CTA's former director of power and way engineering; electro-pneumatic since 1907). Each a
    black desk-high case, its levers in a row along the top (red a signal, red and yellow a signal and trip, black a
    switch) over a sloped panel of indication lights (Christy's photograph of the smaller machine). ESTIMATED: their
    sizes (levers 2.5 in apart), the smaller under the south window (Christy: "the seat behind the console" looked
    south; in 1962 the bridge panel hung before that window), the larger under the north one (the towermen watched
    north and east and kept mirrors for the west). ASSUMED: the smaller machine already there in June 1950 (the text:
    "may have been installed early in the CTA period"; the routing it served began on 15 January 1950), and a track
    diagram standing on the larger machine's back.
  - a desk by the east wall with the train sheet, a telephone and a gooseneck lamp, a calendar and a rack of papers
    on the wall (1962); a chair; a stool at each machine (ASSUMED).
  - an iron stove against the west wall south of the bay, under the pipe in the roof (the text: "a small iron
    potbelly stove in the corner of the room").
  - two lamps hung from the ceiling under shallow shades (ASSUMED: nothing shows what lit the room in 1950; in
    Christy's night view it is all but dark, as a tower's was kept so that the towerman could see out).
  - walls dull green, ceiling a dull cream, floor dark (ASSUMED; dark in the views of 1962).
  - Left out: the panel for the two river bridges hung from the ceiling (1956); the squawk box (1962); the towerman
    (the model draws no figures anywhere); the lower room (relays and air valves: never photographed, its windows
    are dark panes).
- **How it is drawn**, by the means the depots, the shops and the buildings already use:
  - The upper storey's windows are holes cut through the walls, each with its reveals, casing, sashes and meeting
    rails; the glass is clear and drawn see-through (the depots' glass and their colour). It goes into the section's
    own mesh, whose see-through faces are drawn with the scene's other glass after everything opaque.
  - The room's every face is a surface its lamps light (a normal of length 2 and the lamps' threshold in the alpha,
    `src/gfx.h`), as a lit shop's walls are; the ceiling is in squares whose corners are lamplit or not by their
    distance from the two lamps, so that it is brightest over them and dies away toward the corners. The bulbs are
    lamps; the machines' indication lights burn day and night. By day the room is seen by daylight, dim because its
    colours are dark.
  - The two lamps outside light what stands near them and a pool on the planking, the shed's lid and the stair's
    landing under them, vertex by vertex, so that a face only partly within reach fades across. Nothing is floodlit.
  - Near and far: the whole tower (3,855 triangles, and 26 of glass) is in the section's near mesh, drawn while the
    section is within 1,665 m of the eye; beyond that a plain form of 66 triangles (the masses, the roof, the upper
    windows as panes that light at dusk). The stand-in was about 110 triangles.
  - `src/world.cpp` only calls it (`tower18_build`, in place of the stand-in, which is taken out).
- **Where it stands.** `tools/tower18.py`'s point and facing are kept (TOWER18 in `src/gen/junctions.cpp`). The
  building's middle is set 0.25 m east and 0.5 m south of the point: being 1.3 m longer than the stand-in and having
  the bay, it would otherwise have stood 1.7 m from two tracks' centre lines. It stands on planking 8.5 m by 8.2 m
  between the tracks, its top level with the ties' tops, on five floor beams and a stringer, with a pipe railing
  along its three open edges. ASSUMED: all of that (in life the whole junction was planked between the rails, and
  no view shows the steel under the tower).
- **Clear of the tracks**, measured against every track's centre line as drawn (`src/gen/branches.cpp` and the
  route): the Wells Street southbound track, straight, 2.00 m from the bay (which begins 2.3 m above the rails),
  2.10 m from the shed, 2.55 m from the lower storey; the westbound Lake Street track, straight there, 2.08 m from
  the band and 2.17 m from the lower storey; the Outer-Loop-around curve (35 m radius) 2.78 m from the railing and
  3.20 m from the stair; the Inner Loop's curve 6.7 m; the Lake Street trains' curve in 9.0 m; our own curve 11.9 m.
  A train's side taken 1.50 m from its centre line (the widest car drawn is 2.79 m), and on the curves the swing of
  a 13 m body's middle or a 14.6 m car's ends (0.5 to 0.65 m) besides: the least room left is 0.50 m, at the bay.
  The awning's edge hangs 1.35 m from the southbound track's centre line and its lowest point is 4.28 m above the
  rails, 0.44 m over the tallest car's roof (3.84 m); the eaves are 1.5 m over it. In life a train's roof passed the
  bay at arm's length (1953).
- **What the photographs say of its place** (nothing was changed in `tools/tower18.py`). In the 1969 view from
  the dead-end eastbound track, that track's bumping post stands before a point 1.2 m south of the tower's north
  wall: the tower's middle then stood about 1.7 m south of the eastbound track's line, where the model's is 1.25 m
  south of it (and the tool's point 0.75 m). ESTIMATED from one photograph, to perhaps 0.3 m.
- **Not known, or not right.**
  - The 1950 photograph shows horizontal banding low on the north end of the east side that could not be explained
    (boards, or steps to a door); the model has a plain wall there.
  - The north side and the east side's windows before 1962; whether the door was already where the stair's head
    puts it; the lower storey's door at track level (the text; the 1930s view shows a doorway under the stair's
    landing, which the boarding of 1953 covers: not drawn).
  - The upper roof may have been a little flatter or steeper than drawn; the awning's stripes and colour; the
    tower's own colour in 1950, of which the only colour view is a small copy of a contrasty slide.
  - The junction's signals, the air pipes and the switch machines the tower worked are not drawn (the section
    above).
  - One of the scene's street lamps stands about 0.7 m south of the planking's edge, its head near the deck's level
    (it was there before; left alone).
- **Checks.** No tests and no web build were run for this (a building only: by the project owner's rule all
  testing waits for the publish). The distances above are printed by a measuring script from the tracks as
  generated, and views were rendered along each track past the tower. Rendered with the reference renderer by day
  and at 9 p.m. from the cab both ways, close to through the glass, from the street and from above, on both lines,
  in snow, and beside the photographs from the photographers' places. The new source calls nothing but the mesh
  builder and the page's sine and cosine, and has no globals initialised at run time.

## Station platforms on their own ground, and the way to them (0.2.63)

Reported at 68.3 mi (Klinkert Road's platforms, 68.17 to 68.22): "platforms are drawn at rail level whatever the ground
beside them does". They were: a platform was a slab at the rail's level with a skirt 1.6 m deep, the same on a bank, in
a cutting and across a bridge.

- **The audit** (`STATIONAUDIT=1 ./build/shot`, and with `LINE=1`; it measures the builder's own list of platforms against
  the ground as it is drawn, every 1 m along and 0.45 m across). Before: of the 51 stations of the main line that have
  platforms beside the track (102 platforms), six ran out over a railway bridge's opening (Dodge Avenue 35 m of its 76,
  Downey's 23 m, Highmoor 8 m, State Line 6 m, Zion and Oklahoma Avenue 1 m, with nothing under them down to the street);
  five more had a platform whose back hung clear of the ground (0.1 m at South Milwaukee Road, 0.4 m at Grange Avenue,
  0.6 m at Glenayre, 3.3 m at Drexel, 5.0 m at North Chicago Junction; Oklahoma Avenue's, beyond its bridge, 8.8 m on a
  bank 10 m high); seven had one buried in the bank (0.1 m at Lake Bluff to 3.5 m at Horlicks Road; one of them
  Wilmette Avenue's on the Evanston line). The cause is in how the ground is drawn: the formation is 2.7 m wide outside a track's centre
  and the ground runs from its edge straight to the first surveyed column, 8 m from our track, which is only 4 m from
  the other track's centre; so a west platform (its back 8.6 to 9.5 m out) always lay beyond the foot of that slope, and
  any bank or cutting of a metre showed. At another nine stations nothing hung, but the skirt stood as a dark wall 1.2 to
  1.8 m high behind a platform a step above the rail (Klinkert Road's: 1.3 m). The stand-in station houses of the
  fifteen Skokie Valley locals hung too: their walls stopped 0.4 m under the rail, 2.5 m over the ground at Highmoor,
  0.8 to 1.1 m at Glenayre, Woodridge and Sheridan Elms.
- **A low platform has a bench** (`src/world.cpp`, "Stations on their own ground"): the formation is carried out level
  under the platform and half a metre behind it, 2 m beyond its ends and eased in and out over 4 m more. From the bench's
  edge, on a bank the fill is widened (1 in 1.5 down to the ground as surveyed); in a cutting the bank is cut back and the
  ground steps up 0.2 m behind the edge, where a retaining wall stands (`src/sim.cpp`, `platform_fitted`) as high as the
  ground it holds, returning towards the track beyond the platform's ends; on the level it runs out over a metre. Two
  columns each side of the ground's mesh carry it (away from a platform they lie on the formation's edge and draw
  nothing), with a row of the mesh at each end of a bench, so the ground asked for anywhere (poles, masts, trees,
  buildings, streets) is the ground drawn. A bank more than 2.2 m high is not widened (over the next metre of height the
  bench draws in to nothing): the platform there is a timber deck on posts with caps across, a railing along its back
  and across its end (all of North Chicago Junction's west platform on the curve, where Railfan & Railroad has "wooden
  platforms wrapped against a sharp main line curve"; Oklahoma Avenue's west platform). A platform on its bench has a
  ramp at each end.
- **Clear of the bridges.** A platform keeps 7 m from a railway bridge's abutment (the wall, as "Bridge abutments
  rebuilt" above lays it). Where the bridge stands on the slant the ground's rows lie on the slant with the wall for some
  way beyond it, and a bench is laid in rows square to the track: there the platform also keeps out of the stretch
  where the rows are more than 2 cm in the metre off square (`shear_reach`; 31 m more at Highmoor, 23 m at Drexel, 9 m at
  Dodge Avenue, nothing at the bridges within a degree of square). A platform still called at is cut short (Downey's by
  31 m to 72 m, Highmoor to 52 m, State Line to 62 m, Zion to 95 m, Drexel and Oklahoma Avenue to 48 and 68 m; a train's
  front stands where it did), a closed one moved along whole (Dodge Avenue's, 53 m back towards Howard Street). Its
  lamps and shelter stand only where the platform is, and a stand-in house beside it (Highmoor's moved 6 m with its
  platform). About an abutment the bench stands on the bank as the abutment holds it (`bank_ground`).
- **The high platforms of the 'L''s closed local stations** (Ridge Avenue to Main Street) are wooden decks at the cars'
  floor on two rows of posts down to the ground, with a railing along the back: they were solid blocks 2.65 m deep.
  Ridge and Asbury Avenue had "short, dual side platforms which could accommodate no more than two or three 'L' cars",
  one end under the street's viaduct and the other under the station house, which stood over the tracks beside it, east
  of Ridge Avenue and west of Asbury Avenue (chicago-l.org): they are 42 m now, from under the bridge to that side (they
  were 76 m, centred on the bridge), and the stairs come up to the bridge from that side. Their station houses are still
  the stand-in on the bridge. NOT put right, because it needs the tracks spread, which is another piece of work: Dodge
  Avenue, Crawford, Kostner, Oakton and Main had a single island platform between the two tracks ("set between the
  tracks with a single high-level island platform projecting from the rear of the station house", chicago-l.org; Dodge's
  on the viaduct over its station house east of the street); they are drawn as two side platforms on tracks 13 ft apart.
- **The way to a platform** (`station_way`): from a street that crosses on the level within 45 m, a beaten cinder path
  along the shoulder to the foot of the platform's ramp (30 stations of the main line, the Evanston line's two); where the street passes under the line, steps down
  the bank from the platform's back and a cinder path from their foot to the street (Highmoor, Downey's, Zion, State
  Line, Drexel, Oklahoma Avenue): the path keeps along the bank and near the abutment bears out to where its wall has
  run down to nothing, passes the wall's end and stops in the street; and where one of the scene's cinder paths to a station begins behind the platform,
  steps down to it if it lies lower (the west platforms of Dempster Street, Deerpath, North Chicago Junction, Three Mile
  Road, Five Mile Road and College Avenue). The steps are timber, with a handrail each side, on posts where the bank
  falls away faster than they do. ASSUMED, all of it.
- **The stand-in houses** have their floor at the platform's level and their walls down into the ground under every
  corner; where the ground stands higher than the rail the house stands on it. A stand-in's lot of cars is not laid
  where a branch or a siding is drawn (at Downey's it lay across the branch east of the station, its cars on the rails).
- **Sources.** For Ridge, Asbury, Dodge, Kostner, Oakton and Main: chicago-l.org's station pages, quoted above. For the
  rest no drawing or photograph of a platform's foundations was found: widened fill, a retaining wall and timber on posts
  are the usual forms of the time, and which a station had is decided here by its ground alone. Every size is ASSUMED
  (posts 0.2 m square 5 m apart, a deck 0.25 m deep, railings 1.05 m, walls 0.35 m thick, steps of 7 1/2 in on 11 in).
- **After** (the same audit): no platform over a bridge, none buried, none with a face clear of the ground; every low
  platform's top 0.77 m over its bench or on posts; retaining walls of 0.5 m and more at 17 stations (1.4 m at
  Northbrook's west platform, 1.3 m at Downey's, 1.2 m at College Avenue). The stations that hung, were buried or lay
  over a bridge:

| mi | station | kind | before | platforms now (m along the line) | now |
|---|---|---|---|---|---|
| 18.07 | Dodge Avenue | closed 1948 | 35 m of it over the bridge; hung 4.2 m clear of the ground | 29040 to 29116 | timber decks on posts, 76 m |
| 23.79 | Glenayre | local | hung 0.6 m clear of the ground | 38184 to 38288 | on its bench; path from the crossing |
| 28.89 | Northbrook | local | 0.6 m deep in the bank | 46398 to 46501 | on its bench; retaining wall west 1.4 m; path from the crossing |
| 33.62 | Highmoor | local | 8 m of it over the bridge; hung 4.2 m clear of the ground | 54069 to 54121 | on its bench; steps and a path to the street under the bridge |
| 40.18 | Lake Bluff | local | 0.1 m deep in the bank | 64574 to 64678 | on its bench; retaining wall east 0.5 m, west 0.8 m; path from the crossing |
| 42.12 | Downey's | local | 23 m of it over the bridge; hung 3.3 m clear of the ground; 0.5 m deep in the bank | 67729 to 67801 | on its bench; retaining wall east 0.5 m, west 1.3 m; steps and a path to the street under the bridge |
| 42.77 | North Chicago Junction | stop | hung 5.0 m clear of the ground | 68740 to 68843 | on posts: east 4 of 21 pieces, west 18 of 21 pieces; the rest on its bench; steps to the cinder path |
| 52.03 | Zion | stop | 1 m of it over the bridge; hung 1.0 m clear of the ground | 83648 to 83743 | on its bench; retaining wall west 0.7 m; steps and a path to the street under the bridge |
| 54.96 | State Line | halt | 6 m of it over the bridge; hung 3.2 m clear of the ground | 88392 to 88454 | on its bench; steps and a path to the street under the bridge |
| 72.88 | Horlicks Road | halt | 3.5 m deep in the bank | 117214 to 117290 | on its bench; retaining wall east 1.5 m, west 4.2 m; path from the crossing |
| 73.29 | Rapids Road | halt | 0.2 m deep in the bank | 117876 to 117952 | on its bench; retaining wall west 1.0 m; path from the crossing |
| 83.56 | South Milwaukee Road | halt | hung 0.1 m clear of the ground | 134414 to 134490 | on its bench; path from the crossing |
| 84.10 | Drexel | halt | hung 3.3 m clear of the ground | 135306 to 135354 | on its bench; steps and a path to the street under the bridge |
| 86.24 | College Avenue | halt | 0.4 m deep in the bank | 138718 to 138794 | on its bench; retaining wall east 0.6 m, west 1.2 m; steps to the cinder path |
| 87.28 | Grange Avenue | halt | hung 0.4 m clear of the ground | 140388 to 140464 | on its bench; path from the crossing |
| 90.25 | Oklahoma Avenue | halt | 1 m of it over the bridge; hung 8.8 m clear of the ground | 145186 to 145254 | on posts: east 2 of 14 pieces, west 14 of 14 pieces; the rest on its bench; steps and a path to the street under the bridge |
| 21.63 | Wilmette Avenue | halt | 0.2 m deep in the bank | 34748 to 34824 | on its bench; retaining wall west 0.9 m; path from the crossing |

- **Not right yet.**
  - *Horlicks Road* (72.88 mi): the wall behind its west platform is 4.2 m high and the east one 1.5 m for the first
    20 m. The bank they hold is not the railway's: from s = 117,170 to 117,235 today's elevation data has a ridge 2.5 to
    3.8 m above the rail across the line, the fill of today's Green Bay Road, which is drawn as a level crossing dipping
    through a notch in it. It wants flattening in the route's ground (`FLATTEN_NAMES` in `tools/build_route.py`, at
    the next rebuild of the route); the platform builder cannot take it away.
  - *Briergate and College Avenue*: the street goes over the line on a bridge beside the platform; nothing leads up to
    it (College Avenue's west platform has steps to the scene's path).
  - The overhead's poles and the catenary's masts stand where they did, some through a platform.
  - *The branch lines' platforms* (the Shore Line's and the Mundelein branch's, 23 of them, drawn by `src/world.cpp`
    as low blocks down to the ground): the audit has two under the ground as the strip draws it, at Lake Bluff (the
    branch's platform, 0.8 to 2.2 m under) and one of Downey's Shore Line pair (0.2 to 0.4 m); their tracks' own beds
    are drawn over that ground, and they are left as they are.
  - *The 'L''s stations* stand on the structure or the walled fill and were only measured: where a station house
    stands out on posts with a stair each end (the Loop and the two-track 'L' to Chicago Avenue) each stair's foot is
    within 0.25 m of the ground under it. The Milwaukee terminal's platforms stand in its paving.
- Changed: `src/world.cpp` (the bench in the ground's strip, the list of platforms), `src/sim.cpp` (the platforms,
  walls, steps and paths, the houses' foundations), `tools/shot.cpp` (the audit). No generated data changed. The quick
  tests passed once with this in (242,301 checks, none failed); the drives past the stations were not run (all testing
  now waits for publishing).

## Racine: the depot on the west side, the shelters across the tracks (0.2.63)

The open note was "Racine station on the west side". What stood where was read from four photographs, not from a map
(the Sanborn map of 1933 stops short of West Racine):

- *The railway's own two* (the Illinois Railway Museum's Strahorn Library): "C.N.S.&M.R.R. New Shelter Station, Racine,
  Wis., No 31, May 28, 1923", taken on West Boulevard's west walk looking north, and "Racine Station No 120", a winter
  after, looking west across West Boulevard. West Boulevard runs 20 m east of the northbound track (today's map), so
  both show the EAST side of the line: a long open shelter under a hipped roof on posts, with benches, along the
  northbound platform, and at its north end, between the platform and the street, the glazed shelter with its flat roof
  on two square pillars, whose porch and glazed double doors face the street.
- *Tom Gildersleeve's colour slides of 16 December 1961* (The Trolley Dodger, tag "Racine"): a southbound Electroliner
  seen from the Washington Avenue crossing looking north, with the open shelter and its RACINE board (gold on black)
  and the flat roof behind it on the right, and on the left, beyond a supermarket's car park, a frame building with
  blue-green siding, six-pane windows, a brown shingle hip roof and a brick chimney; and a northbound Electroliner seen
  from beside that building looking south, its canopy on posts along the southbound platform on the right, the open
  shelter and the small panes of the glazed one on the left, Washington Avenue's flashers beyond. A third slide,
  looking north from the north end of the platforms, has a car park on the west and open ground on the east.

So: the depot stood WEST of the tracks, 45 m and more north of Washington Avenue (the model had it there, from the 1958
USGS sheet: kept, good to about 15 m along the line); the open shelter and the glazed shelter of 1923 stood EAST of them,
on the northbound platform by West Boulevard. The model had the glazed shelter on the depot's own side, south of it, with
its doors to the track, and nothing on the northbound platform.

- Changed (`src/depot.cpp`, the Racine station's particulars and `station_model`; `data/prominent_wis.json`, its record;
  `src/gen/skyline.cpp` by `tools/build_skyline.py`: the record's two colours, nothing else): an open shelter 23 m long
  under a hipped roof on the northbound platform, opposite the depot's south half, the RACINE board under its eave and
  across its south end; the glazed shelter behind its north end, 6.4 by 4.3 m with a porch 2.3 m deep on two pillars
  towards West Boulevard, doors to the street; lamps hang under the open shelter (`src/sim.cpp` already hung them
  under a far shelter). The depot, its canopy, the fascias and the posts are the blue-green of the slides, the roof
  brown, the boards' letters gold.
- ASSUMED: that the paint of 1961 was the paint of 1950 (no colour view of 1950 was found; the cream and dark green
  drawn before rested on nothing); every size (the open shelter's length from the five bays the 1923 view shows and the
  slides' perspective); how far north of the street each stands.
- The freight side: CERA Bulletin 107's map has a "Racine M. D. Track" (Merchandise Despatch; installed about 1919) WEST
  of the line south of Washington Avenue and a passing track EAST of it just south of the station (another piece of
  work is drawing the line's side tracks from those maps). A slide of the same day in 1961, looking south across
  Washington Avenue, shows a low dark frame building with a hipped roof and a band of windows at the south-west corner
  of the crossing: it may be the Merchandise Despatch station, which is not established, and it is not drawn. No
  crossing-gate tower shows in 1961 (flashers); whether one stood in 1950 was not found.
- The platforms run 103 m north from 14 m beyond the crossing on both sides, as before; a train's stopping place is
  unchanged. The photographs show the southbound platform at rail level and wide, paved, with the car park against it,
  and the northbound one a step up with a concrete edge: both are drawn a step up.

## The Skokie Valley against its old roadbed: a measurement (0.2.63)

In Wisconsin the track was moved onto the old roadbed where the elevation data shows it to one side ("The track moved
onto the old roadbed", above), and the note there said the Skokie Valley's readings "jump from side to side". Measured
again from Dempster Street to North Chicago Junction (34.0 km), with three witnesses, by `tools/roadbed_measure.py`
(it writes three tables and a plot into a folder outside the repository and changes nothing). "Off" is how far the old
roadbed's middle lies EAST (+) or WEST (-) of the middle of the two tracks as drawn.

1. **The power company's towers.** The company's cross-section puts a tower's centre 5.6 m east of the northbound
   track; 123 towers of the line that stands there today are on the map (OpenStreetMap) between 22.4 and 38.5 mi. Their
   distance from the drawn track, less 5.6 m: median +0.8 m, standard deviation 1.8 m, 79 of the 123 within 2 m. By
   stretch: 22.3 to 25.6 mi (37 towers) median +0.1 m; 26.2 to 28.7 mi (30) +2.6 m, every one between +1.6 and +3.6; 28.7
   to 30.7 mi (6) +3.6 m; 31.3 to 33.6 mi (12) +0.8 m; 33.7 to 36.5 mi (27) -0.7 m; 37.0 to 38.6 mi (11) -2.0 m.
   ASSUMED: that today's towers stand where those of 1926 did.
2. **The air photographs** (Cook County 1938, Lake County 1946): the light band of the two tracks' ballast, about 10 m
   wide, found every 50 m in the grey level across the line (591 of 681 profiles). A photograph's own place on the map
   may be metres out, so where the Chicago & North Western's track is on today's map from a survey of its own (Lake
   County; in Cook County it is drawn at an ASSUMED 19 m from ours and is no witness) the reading is corrected by how
   far that track's band lies from the mapped track (302 readings; the correction's median -0.4 m, quartiles -1.5 and
   +0.6 m). Calibrated: 32 to 33 mi median -1.4 m; 33 to 38 mi +1.8 to +3.2 m mile by mile; 38 to 39 mi +0.8 m; 40 to 43
   mi -1.6 to +1.7 m. Not calibrated (Cook County): +3.5 to +10 m, which says more about the photographs' fit to the map
   than about the track. The band may also be wider to the east than the roadbed (a walk, the towers' strip): a metre or
   two of this reading is not the track's.
3. **The ground today** (USGS 3DEP, cells of about 2.4 by 3.2 m; a cross-section every 25 m): a level shelf standing
   above both its flanks or below both, its middle half way between the two places where the ground has fallen half way.
   One was found within 14 m of the tracks in 344 of 1,362 cross-sections (226 more were the Chicago & North Western's
   bank, 139 a shelf further off, 653 none): median -3.8 m, but in two families, about -6 m and about +7 m, with few
   near nought. The Chicago & North Western's roadbed lies against ours on the west and the towers' strip on the east,
   and the shelf read is as often the two together as ours alone. As the earlier note said: nothing to follow.

**What it comes to.** Nowhere do the witnesses agree on a shift as large as Wisconsin's (4 to 13 m). The towers, the
cleanest of the three, put the drawn tracks within 2 m of their place for most of the way, and 2 to 4 m WEST of it from
Northfield to Woodridge (26.2 to 30.7 mi, 7 km), where the photographs and the ground's eastern family at least agree in
direction. From Highmoor to Deerpath the calibrated photographs say 2 to 3 m west as well, and the towers there say
within 1 m: no agreement. **Recommended:** leave the Skokie Valley's track where it is while the route's tracks are
being worked on; if it is ever re-laid, the one change with two witnesses behind it is 3 m to the east between 26.2 and
30.7 mi, eased in and out, entered in `data/roadbed_shift.json` like the Wisconsin shifts, with every station's place
along the line held (a sideways shift of 3 m changes the line's length by a few decimetres at the curves either end).
Nothing in the picture shows the 3 m: the towers are drawn at the cross-section's distance from the track, not at
their mapped places. One more thing seen in passing: the photographs could give the Chicago & North Western's real
distance from our track in Cook County (it is ASSUMED 19 m; two light lines show about 21 and 30 m west of the middle
of our two tracks at 23.5 mi), which was not followed up.

## "Tracks through the station at 17.2 mi": looked at again on both lines (0.2.63)

Reported long ago for about s = 27,680 m, just north of Howard Street; map tracks lying across our line there were
left out then as the likely cause, and the junction has been laid again since. Rendered now from the cab both ways and
from above on both lines, and measured (`STATIONAUDIT=1`: every side track within a station's width):

- **Main line** (Howard Street to Asbury Avenue, 16.7 to 17.6 mi): only the two running tracks in the cut. No side track
  lies within Ridge Avenue's platforms (17.37 mi) or Asbury Avenue's, and none crosses the line at 17.2 mi.
- **Evanston line**: at 17.2 mi only the two tracks on the fill (the Skokie Valley's two diverge to the west below it).
  At South Boulevard (17.39 mi) a third track leaves the northbound track in the middle of the station and runs north
  309 m down the east side of the fill, with a spur of 122 m off it. It is not a stray: it is the South Boulevard team
  track ("A spur track -- sometimes called the 'team track' -- diverges from the northbound track in the middle of the
  station and continues a short distance to the north", chicago-l.org, which has it in a photograph of 10 September
  1963 and in use for freight until the 1960s). It passes east of the station's island platform and over no building;
  the station house is under the tracks at the street.

So no track runs through a platform or a building there on either line. Nothing was changed for this.

## Milwaukee: buildings of 1951 beside the line that are gone, and stand-in houses on open ground (0.2.63)

A sweep of Wisconsin for buildings that stood within about 150 m of the track about 1950 and are neither on today's map
nor already recorded (`data/demolished_wis.json`, `data/reconstructed_mke.json`, the landmarks).

**How it was swept.** The roofed ground of each period photograph (`build/air/roof/`, one cell of about 6 m) was set
against the buildings the scene keeps from today's map: patches of 900 m² and more of roofed ground within 150 m of the
line that no kept building stands for. Then the photographs themselves were read by eye where the list pointed and where
the scene was emptiest.

- **Racine**: no air photograph of the period is on disk; the fire-insurance map of 1933 already gives the scene 454
  buildings that are gone or unmapped today. Nothing added.
- **Kenosha** (photograph of 1937): one patch, at 60.39 mi, 137 m east, about 29 by 88 m, with one stand-in on it.
  The photograph's tiles for that place are not on disk, so it was not looked at. Nothing added.
- **Milwaukee** (photograph of 1951): 90 patches. Eighty already carry stand-in houses or lofts (the freeway corridor's
  and the photo survey's). The ten that carry none were looked at on the photograph: rows in a market garden, the
  line's own ballast and two bridges, fields, a bare lot, the Town of Lake water tower (which has its own model) and
  back lots in blocks already full of kept houses. None is a missing building. The roundhouse and the buildings of
  the Menomonee valley below were found by eye: the roofed-ground map scores their dark roofs low.

**What was traced** (`data/traced_wis.json`, ten outlines, by eye on the 1951 photograph enlarged three to four times,
good to about 3 m; each checked on an overlay against the photograph, the track drawn and the buildings kept):

| at | east of our track | outline | height | what |
|---|---|---|---|---|
| 90.54 mi | 29 to 128 m | ring sector, 6,620 m² | 6 m ASSUMED | roundhouse of the engine terminal in the steam railroad's yard: 206 degrees of a ring about its turntable, inner radius 39 m, outer 70 m, the south-west stalls built out to 80 m |
| 93.02 mi | 59 to 109 m | 50 by 11 m | 6 m ASSUMED | long shed in the yard south of the warehouse |
| 93.05 mi | 25 to 39 m | 13.5 by 75 m | 10 m | warehouse beside the 6th Street viaduct, north of Oregon Street |
| 93.18 mi | 26 to 35 m | 8 by 33 m | 6 m | building in the coal yard |
| 93.26 mi | 9 to 35 m | 25 by 34 m | 7 m ASSUMED | building beside the viaduct south of the river |
| 93.28 mi | 46 to 69 m | 23 by 18 m | 11 m | building in the yard south of the river |
| 93.31 mi | 21 to 29 m | 8 by 38 m | 8 m | narrow warehouse on the river's south bank |
| 93.31 mi | 94 to 130 m | 35 by 26 m | 15 m | mill or works on the river's south bank |
| 93.43 mi | 18 to 123 m | 101 by 21.5 m | 6 m | freight house on the north edge of the Milwaukee Road's yard |
| 93.47 mi | 13 to 73 m | L, 2,130 m² | 22 m | tall building east of the viaduct's north end, south of Clybourn Street |

- Heights are ESTIMATED from the length of each building's shadow. The scale is the viaduct's own: its deck, 13 m over
  the Menomonee River, throws 13.5 m of shadow on the water, so a shadow is about as long as its building is high. Where
  no shadow can be read the height is ASSUMED and marked so in the file.
- The scene draws a works with storeys of 5.5 m (`src/buildings.cpp`), so the file's `levels` are heights in those
  storeys (one to four), not counted floors. Each record keeps its `height_m`.
- What each building was is not known beyond what the photograph shows. The freight house's owner is ASSUMED from its
  place beside the Milwaukee Road's yard. The roundhouse's railroad is ASSUMED (the Chicago and North Western's yard at
  Chase Avenue lies there); no written source was read for either.
- Two outlines are drawn short of the photograph's. The building at 93.26 mi loses 3.6 m on its west side: the viaduct
  as modelled lies that much nearer to it than the photograph's (our track is about 4 m east of the middle of the
  photograph's deck there; the photograph's own registration is not checked). The freight house loses 32 m at its east
  end (133 m on the photograph), where a yard track is drawn across it.
- The building east of the terminal's platforms was traced and then left out: the terminal's own record already has it
  (its freight house, 25 by 47 m).

**Stand-in houses on open ground.** The same reading showed invented stand-in houses standing where the photograph
shows no roof: the survey had read the viaduct's shadow, bare bright earth and standing railroad cars as roofs. The file
lists seven pieces of such ground (`open`): the car park and the viaduct's shadow west of the viaduct at 93.0 mi, the
yards east of it, the engine terminal about the roundhouse (turntable, radial tracks, ash and sand), the bare lot
between the line and the steam railroad at 90.31 to 90.45 mi, and the fields east of the line at 86.99 mi north and
south of the lane. Against the last scene built that takes out 125 stand-ins: 29 in the fields, 37 on the bare lot,
37 about the roundhouse, 22 in the valley. No building kept from today's map lies in any of them.

**How the scene takes it** (`tools/build_scene.py`, at the next scene build; none was run for this). Each outline
becomes one plain industrial building on its traced footprint, tagged `air-photo` and `outline-air-photo`, confidence 2,
with ids from -96000. An outline is left out, and named in the build's output, if its middle is in water or on a
landmark's ground or its edge within reach of track; offline tests with the same rules pass all ten (least distance to
other track drawn 7.7 m, the freight house; no landmark's ground within 60 m). A stand-in whose middle lies in a traced
outline or in the listed open ground is not placed. The build prints how many outlines were placed and how many
stand-ins were left out.

**Seen and not traced** (candidates, each clear on the photograph): the grain elevator east of the viaduct at 93.03 mi
(140 to 170 m out, its form not clear enough for an honest outline); a long building on the canal's bank at 93.07 mi
(110 to 170 m east); the engine house north of the roundhouse at 90.60 mi (50 to 100 m east; stand-in houses stand on
it); four farmsteads on the road east of the fields at 86.99 mi (100 to 125 m east, no outline in the scene); the
building against the viaduct's west side at 93.05 mi (two stand-ins stand for it). The stand-ins were checked against
the photograph only at the places named here: the same fault (houses invented on bare ground) is likely elsewhere along
the 12,574 stand-ins of Milwaukee and was not swept for.

**In passing: the track beside the roundhouse.** On the same photograph the double track north of the bridge over the
steam railroad lies west of our line: by 8 m at 90.55 mi, 13 m at 90.59 mi and 15 m at 90.63 mi, growing northward;
south of the bridge (90.3 to 90.45 mi) the two agree within about 3 m. Read at three places on one enlargement, not
measured further and not acted on. The roundhouse therefore stands 29 m from our track where it stood about 42 m from
the real one.

## Tower 8 as it was in 1950; the Metropolitan trains out by the Inner track (0.2.63)

The junction at Wells and Van Buren Streets had been laid in 0.2.26 with two curves each way ("two left, two right"),
with no track plan to go by. So the only way west left the Outer track, the Metropolitan trains' course had to reach
that track by a crossover at Washington Street which 1950 did not have, and it went round the Loop once and three
quarters to do it. The owner: "remove scissor if not from 1950". The junction is laid again from a plan.

**Sources.**
- The track map book of about 1950 scanned by the Illinois Railway Museum ("119 Page Detailed Track Map Book c1950",
  irm-cta.org, Route Maps): the sheet "Union Loop" and the sheet "Chicago Rapid Transit Co., Met. Main Line, Canal St.
  to Loop Jct., approx. scale 1/2 in = 100 ft". They draw every switch. Tracks are drawn several times too far apart, so
  neither gives a radius; along the streets the Metropolitan sheet is to its scale (Wells Street to Franklin Street
  131 m on it, about 125 m on the ground).
- chicago-l.org, Tower 8: "a T-shaped junction"; the Metropolitan's trains ran right-handed and used the Inner Loop
  only; "by the mid-1930s, a stub track had been added diverging to the west from the Outer Loop track ... it ended in
  a bumping post rather than actually continuing to the West Side Connector"; the tower "a two-story affair set south
  of the junction, cantilevered off the elevated structure over the corner"; taken out of use 11 October 1955.
  Photographs there of 1937 and of the 1940s looking west ("a Metropolitan Division train crosses over to the Inner
  Loop track at Van Buren and Wells").

**What they show, and what is laid** (`tools/tower8.py`, called from the Tower 8 block of `tools/build_branches.py`):
- Both connector tracks run straight in along Van Buren Street, the north one into the Inner Loop track and the south
  one into the Outer, as before. The north one crosses the Outer Loop's curve on the level, 17.9 m east of the Outer
  track's line in Wells Street.
- The way out: off the Inner track in Wells Street where its own curve leaves it (a wye, as the map draws it), round
  to the west on 30.0 m, across the Outer track's curve at about 41 degrees, onto the north (westbound) connector track
  26.1 m west of the Outer track's line.
- The way in: a crossover in the junction's west side, off the south (eastbound) connector track from 37.4 m west of
  that line onto the north track 0.9 m east of it, 38.39 m over all. A train runs on straight into the Inner Loop track.
- The dead end: off the Outer track westwards from where its curve begins, 30.0 m radius, 12.0 m long, a bumping post.
- A pair of scissors between the connector's tracks from 76 to 38 m west, between the way in and the platforms of
  Franklin and Van Buren; and a crossover from the Inner track to the Outer in Van Buren Street from 77 to 115 m east
  (Sherman Street), short of the platforms of LaSalle and Van Buren.
- Gone: the two curves westwards of 0.2.26 (the Outer track has no way west; the south connector track has none from
  Wells Street); the single crossover `tools/old_l.py` had where the scissors are; and the scissors' second hand at
  Washington Street (`tools/tower18.py`), which had been kept for the Metropolitan trains.
- ASSUMED: every dimension. The way out takes the Inner curve's own radius. The crossovers are those of Tower 18 (1 in
  6 frogs, curves of 87 m). The way in ends about under the Outer track's line, where both sheets draw it. The scissors
  are placed next west of it (the Metropolitan sheet has them some 40 to 60 m west of Wells Street; laid with Tower 18's
  longer crossovers they reach 76 m). The dead end's length. That the way in and the scissors are two things, as the
  Loop sheet draws them: on the Metropolitan sheet they run together.

**The Loop's own two curves here.** The Outer track's points round its curve stood a pitch apart, put on the route's
southbound line as an earlier step had it, up to 0.23 m from the curve the player's train follows (the route's line has
11 stations round it, within 0.023 m of a true curve of 34.0 m). Both curves' points now lie on the true curves at half
the pitch, so the rails drawn are where the train runs.

**The connector.** Its two tracks left the junction each on its own Loop track's heading as today's map has it, a
fifth of a degree apart: 4.0 m apart at Wells Street, 4.5 m at 80 m west, 5.2 m at 200 m. They run parallel now, 4.01 m
apart, as far as Market Street. And the connector began 0.74 m below the Loop (the elevation data's level for the
street), coming up to it on a grade of 1.6 per cent inside the junction; it leaves the Loop at the Loop's own level now
and falls 0.17 m in the first 110 m (`tools/old_l.py`). The platforms of Franklin and Van Buren follow their tracks.

**The structure** (`src/gen/junctions.cpp`, with Tower 18's). No track inside the junction sets bents of its own.
Seventeen bents across the two streets and at the four corners of the crossing, their columns on the rows of the
streets' columns (1.7 m outside each outer track) or outside them, none in a roadway between rows; floor between
tracks that part or meet a deck's width apart (168 pieces). The tower stands south of the south track over the corner,
carried out on two girders: a plain two-storey building with a hipped roof, a band of windows, a door at track level
and an outside stair (`src/world.cpp`, `build_tower8`: the simple form that stood for Tower 18 until that tower had its
own model; chicago-l.org describes the two towers in the same words). ASSUMED: its size, colours, the stair's wall and
its place to a few metres. Not lit at night. No third rail is drawn (no side track
round the Loop has one but Tower 18's).

**The Metropolitan trains' course** (`tools/build_cta_paths.py`): in on the eastbound track, over the way in, once
round the Inner Loop, out by the way out: 5,124 m and 14 calls (Canal, Franklin and Van Buren, the nine Inner Loop
stations from LaSalle and Van Buren round to Quincy and Wells, Franklin and Van Buren, Canal), where it was 8,280 m
and 24. Nothing of theirs runs along the Outer track.
- The other courses against the file before: Kenwood, Stock Yards, the Evanston shuttle and the two South Side courses
  the same to the point. The Ravenswood, the Ravenswood by the Inner Loop, Lake Street and the Evanston Express have
  the same number of points, lengths and stops, their points from Tower 8 on within 0.20 m of where they were (the
  curves moved onto the true ones). The Wells Street Terminal course has the same points and one stop 3 m along.
- Fifteen minutes from 8:00 with `CTALIST`: Metropolitan trains about, 5 where there were 9 (each is on its course
  five eighths as long); every other service the same number as before; the nearest two cars 3.2 m; none held over
  100 s. Trains logged every 5 s within 75 m of the junction: Metropolitan trains in and out at 6 to 10 m/s without a
  stand; once an Evanston Express on the Outer track stood 5 s for one crossing ahead of it.

**Found on the way.**
- Two flags meant two things. The side-track list marks a line's own track seen from the other line with the same two
  bits that Tower 18's tracks use for a third rail on the left or the right. Since the two were merged, a third rail was
  drawn beside 525 and 508 points of track either side of Howard Street that are not Tower 18's. Tower 18's flags are
  moved to two free bits (`tools/tower18.py`, `src/world.cpp`).
- The course tool read the old 'L' record from `build/line_evanston`, where a copy from the days of one run for each
  line still lay; the side-track tool writes it to `build/`. It reads it there now.
- NOT CHANGED: the CTA's trains and the North Shore's other computer-run trains do not see one another (`src/cta.cpp`
  and `src/nsl.cpp` know nothing of each other). Seen from above at 8:00: a Metropolitan train on the way out went
  through a southbound North Shore train on the Outer track. Before, the Metropolitan trains ran along that track for
  700 m, so this is rarer than it was, not new.
- The map book draws more round the Loop than is laid. Not done here: a crossover in Wells Street at Jackson Boulevard
  (Outer to Inner); one in Van Buren Street at State Street; scissors in Wabash Avenue south of Tower 12 and crossovers
  about Jackson Boulevard; at Tower 18 a second crossover at LaSalle Street (Outer to Inner), two of opposite hands in
  Lake Street west of the junction, scissors in Wells Street north of it and a short dead end; and it draws both Lake
  Street tracks straight across Wells Street, which the plan Tower 18 was laid from does not.

**Checks.** No tests were run (all testing waits for the publish). Plans drawn before and after; six views rendered
before and after from the same cameras (above, east, west, the street, the cab southbound twice); trains rendered from
above at four moments. Both tools run again give the committed files. Expected of the tests: the quick checks as
before unless one counts the CTA's courses' lengths; the drive southbound through Tower 8 (the southbound Loop line)
meets the dead end's switch and the way out's crossing on its own track, and the Sherman Street crossover trailing in
from the left. The route, its length and every station's place are untouched; the scene need not be built again.
Not driven by hand.

## CERA Bulletin 107's track maps scaled to the line; the signals, passing tracks, crossovers and crossing protection the maps give (0.2.63)

**What was wrong.** The block signals, passing tracks, crossovers and crossing protection north of Howard Street were
placed from a quick look at the track maps of Central Electric Railfans' Association Bulletin 107, "Route of the
Electroliners" (1963), with most of it ASSUMED: a pair of signals every 1,200 m north of Main Street, ten passing tracks
all beside the southbound main and all 420 m long, the same gates at every crossing. Nobody had scaled the maps.

**The readings** are in `data/cera107_track.json` (the scans are not committed): maps 1 to 3, 5 to 13 and the detail
maps 18 (Lake Bluff), 20 (Great Lakes - Downey's), 21 (North Chicago Junction), 25 (Waukegan) and 27 (the Milwaukee
terminal), 541 items: 117 signals, 97 stations and stops, 88 crossings with their protection, 45 crossovers, 22 passing
tracks and sidings beside the main tracks, 67 spurs and team tracks, bridges, towers, substations, section houses, the
change from third rail to wire, the single track at Austin. Each has its place along the model's line in metres and
miles, the map and page it is on, its pixel on the scan, how sure the place is, the map's dates and whether it stood in
June 1950. The file also gives the legend as read, every map's control points and fit, and what was not read (the Shore
Line on maps 1 to 3, 16, 17 and 22 to 24; the Mundelein Division on map 4; map 15's thirteen industry spurs of the
Weber Industrial District; map 26, read for the Harrison Street yard already; the yard tracks of map 21 one by one).

**How the maps were scaled.** The maps are drawn to a mile scale (about 3.45 m to the pixel of a 400 dpi scan), north
turned 25 degrees on maps 1 to 3. For each, the streets and bridges it shows that today's map has on the model's line,
and the stations whose mileage Employee Time Table No. 58 gives (12.04 at Howard Street to 88.90 at Milwaukee: the
model's line is 105 m longer in those 123.7 km), are control points; one similarity fit puts the sheet on the ground,
every item is dropped on the model's line, and the control points' own misses are taken out, interpolated between them.
The sheets wander: the one fit misses a control point by up to 120 m, and between Sunset Ridge Road and Dundee Road
map 2 is drawn at 2.1 m to the pixel where the rest is 3.4 to 4.0 (Northbrook is crowded, and the cartographer gave it
room). So a place is good to about 25 m beside a control point and 50 to 100 m between two a mile apart; 200 m and more
in the two miles south of Northbrook. A signal is taken to stand at the foot of its mast, which the maps draw along
the track with the disc towards the way its trains run. The detail maps (0.26 and 0.86 m to the pixel) are surer.

**What the maps are evidence of.** Their legend says signals and crossing protection are shown only as they stood at
abandonment in January 1963; tracks, stations and structures carry dates of installation and removal ("i. p. 1931":
installed in or before 1931; "r. b. 1947, 1954": removed between those years). What the dates put outside June 1950
is marked so in the file and left out of the model; what they leave open is marked uncertain.

**Signals** (`tools/build_scene.py` reads them from the file; `SceneSignal` has a direction and a kind). 114 in place
of 75 pairs: 56 for northbound trains and 58 for southbound, each on the right of its own track at its own mapped
place (the maps' pairs stand up to 390 m apart, 152 and 153 at Harrison Street). 94 are automatic block signals with
number plates 89 to 821 (the plate is about ten times the timetable's mileage less 3.2). The rest are the towers'
signals, drawn with two heads: the home signals either side of the Chicago & North Western at Tower KO, Kenosha and
Ryan and of the Milwaukee Road at Racine, those of South Upton Junction, the manual-block signals lettered MB at
Kenosha, Racine and Ryan, and the absolute signals at either end of the single track at Austin and Oklahoma Avenue; and
three approach signals (1A and 30 northbound to Racine and Ryan, one southbound to Racine) with one head. A signal
shows red for a train in the block to the next signal of its own direction and yellow for one in the block beyond.
The model's old signals stood a median 356 m from the mapped ones (worst 2.1 km), and 28 of them stood where the maps
show none within 500 m. ASSUMED: that the signals of 1963 are those of 1950 (the automatic signals date from 1926
and the track they guard did not change; no source for 1950 was found signal by signal); the two-headed form of the
towers' signals (the maps give two discs and no more) with the lower head at red; three numbers the scan does not
give clearly (164, 165, 354). Not drawn: dwarf signals, the towers themselves, a signal at North Chicago Junction the
map gives without its direction, and R10 at Kenosha (not made out).

**Passing tracks** (`tools/cera_tracks.py` plans them, `data/cera107_laid.json` keeps the plan, `tools/build_branches.py`
lays it; the trains' list is `src/gen/passing.cpp`). The model had ten, every one a third track of the route 420 m long
beside the southbound main, joined at both ends, with a crossover beyond each end, placed "to within a mile". Scaled
off the maps, nine of those ten lay EAST of the northbound main, and only four were joined to the main at both ends
(Lake Avenue, Northfield, Northbrook, Zion's east track); the rest were joined at one end only, always the end a train
of that main passes last (east tracks at their north end, Six Mile's west track at its south end), so that no switch
faced the traffic. The old ones stood up to 2 km from the mapped ones (Zion, Racine) and 1.3 km at Briergate.
The route has no third track north of Howard Street any longer. Eleven passing tracks are laid as side tracks on their
mapped sides:

| the map's name (map, printed page) | side | from, to (mi) | length | joined | where the model departs from the map |
|---|---|---|---|---|---|
| Lake Av. Siding, i. 1926 (map 2, p. 175) | east | 24.03 to 24.38 | 555 m | both ends | moved 60 m south so that each turnout crosses the tower strip between two towers (the map: 24.07 to 24.42) |
| Passing Track; Wagner Brothers, Northfield, i. b. 1929, 1936 (map 2) | east | 25.69 to 25.98 | 465 m | both ends | brought back to the main short of Willow Road; the map carries it on behind the east platform to a switch about 330 m north of the road (930 m in all) |
| Northbrook Siding, i. b. 1931, 1936 (map 2) | east | 28.34 to 28.78 | 700 m | both ends | put between Sunset Ridge Road and Dundee Road, inside the 220 m the map leaves open there |
| Zion Passing Track (& Team), east, i. p. 1912-1931 (map 6, p. 178) | east | 52.05 to 52.19 | 235 m | both ends | begun north of the east platform, behind which the map carries it (370 m) |
| Winthrop Harbor Passing Track, i. p. 1931 (map 6) | east | 54.01 to 54.12 | 180 m | north end | its dead end kept clear of the model's platform (the map: 285 m) |
| 51st St. Siding, Kenosha, i. b. 1942, 1947 (map 8, p. 179) | east | 61.49 to 61.61 | 180 m | north end | its dead end kept clear of 52nd Street |
| Racine Passing Track, i. p. 1912 (map 10, p. 180) | east | 70.57 to 70.66 | 150 m | north end | between 13th Street and Washington Avenue (the map: 100 m further south) |
| Four Mile Passing Track, i. p. 1931 (map 11, p. 180) | east | 75.64 to 75.89 | 395 m | north end | |
| Six Mile Passing Track, i. 1917 (map 11) | west | 77.71 to 77.86 | 250 m | south end | begun north of the model's west platform |
| Oakwood Road Passing Track, i. p. 1931 (map 12, p. 181) | east | 80.90 to 81.02 | 195 m | north end | moved 70 m south, clear of Pennsylvania Avenue |
| Oak Creek Passing Track, i. b. 1931, 1936 (map 12) | east | 82.19 to 82.38 | 305 m | north end | ended short of Nicholson Road |

Oakwood Road and Oak Creek are new to the model. A track lies 4.27 m outside its main, drawn out over 60 m from a joined
end. The three on the Skokie Valley Route lie 11 m east of the northbound main, beyond the power company's steel
towers, drawn out over 110 m: the company's cross-section of the route (above, 0.2.34) puts the towers 2.7 to 8.5 m east
of the east track and keeps 31 ft 6 in beyond them "for two more tracks". ASSUMED: that those three sidings lay
beyond the towers and how far out (the maps draw them clear of the main tracks and no more); the 4.27 m elsewhere; that
the tracks of 1963 with these dates stood so in June 1950.
Not laid, though the maps show them beside the main in 1950: Briergate Siding (west, a 240 m dead-end track north of
Old Deerfield Road: the model has Briergate's platforms and the Deerfield Road bridge on its place, see "Found and not
changed"), Zion's west passing track (behind the west platform and over the Salem Boulevard bridge), Kellys Siding at
South Upton, the 63rd Street siding at Kenosha, Downey's Storage, Northfield's Track #9 and the Town of Lake siding
(places not sure). The overhead is not carried over a passing track: the poles and bridge masts stand clear of it and
no wire is drawn above it.

**Crossovers.** The 20 assumed crossovers are gone. Of the 45 the maps name, 29 between the two main tracks north of
Dempster Street that stood in 1950 are laid, 70 m each, all as trailing crossovers (off the southbound main at the
south end, on to the northbound at the north; the maps draw those that can be made out so). 22 are at their mapped
places; seven were moved to the nearest clear 70 m: Sheridan Elms 96 m south, Washington Street 94 m north, Briergate
65 m north, Downey's 45 m south, 52nd Street 36 m north, Six Mile 18 m and Oak Creek 15 m north. The six between Howard
and Dempster (Ridge, Dodge, East Prairie, Crawford, Oakton, Niles Center Road) are not laid: the tracks there are
today's map's. Trains do not use the crossovers.

**How trains use the passing tracks** (`src/nsl.cpp`). A train the player's is about to overtake makes for the next
passing track beside its own main that is long enough for it. One joined at both ends it runs into and stands in
(northbound trains only: all four are east tracks). One joined at its far end only it runs past, stops with its rear
20 m clear of the switch, backs in at 11 mph, stands, and leaves forwards: the move a trailing switch asks for. A
southbound train has one such track on the whole line (Six Mile); south of it a train about to be caught runs ahead
to the end of its run, as northbound trains did before. The player in an inferior train is ordered into a passing
track only where it can run through (the four northbound ones); a southbound player is never ordered aside. Seen in
the renderer's runs (`tools/shot.cpp`): northbound No. 423, come up with by a train driven at the limits from Howard
at 16:37, ran into Zion's track and stood at 52.15 mi; come up with further north (from Howard at 16:52) it ran by
the 51st Street switch to 61.67 mi, backed in and stood at 61.56 mi; a slow northbound local at Northfield was ordered
into the passing track, stood 11.00 m from the main for 4.6 minutes while No. 801 went by, and was released; the
southbound run of No. 800 found No. 708 ahead of it running on to Howard. No North Shore document describing an
overtaking was found (as before). ASSUMED: the leaving signal at the far end of the four through tracks (the maps
show none), and the whole procedure.

**What the regenerated files changed.** The route (`tools/build_route.py`): its third track gone at 850 stations between
24.5 and 78.0 mi and the ground strips beside them; the centre line, the profile and every station's place are
unchanged to the byte, the Evanston line's route and line files likewise. The side tracks (`tools/build_branches.py`):
229 points gone (the 20 old crossovers, 200; a short spur of today's map at Northfield that lay across the passing
track, 13; the first 16 of a spur at Northbrook, which now leaves the passing track at 28.48 mi instead of crossing
it), 775 new (771 of passing tracks and crossovers, 4 of the Northbrook spur), and 80 changed: 79 of the Chicago &
North Western's track beside the old Briergate passing track, re-graded by up to 0.43 m, and one at Northbrook by 6 cm.
The CTA's courses: unchanged.

**What the next scene build will change for these tracks** (the scene was not rebuilt: `tools/build_scene.py` is changed
and was checked against the committed scene's towers without a build). Towers of the power company's line on the strip
no longer keep 5.5 m from our own passing tracks and crossovers: a crossover lies west of them and a passing track
passes behind them, and only a turnout crossing the strip bars a tower (`cera_tracks.tower_blocked`); by that test none
of the 252 strip towers of the committed scene is barred, where the old rule would have dropped 13 (ten beside the three
Skokie Valley sidings, three beside crossovers at 41.7, 42.0 and 45.5 mi). Expected differences from the committed
scene: three strip towers the old crossovers displaced return to their places (about 24.86, 25.60 and 31.40 mi; a tower
or two may shift by 5 to 15 m); one tower of today's map that stands in the Lake Avenue siding (24.23 mi, 9.8 m east of
the track, by the substation) is left out, its wires running on to the next; the Winthrop Harbor substation, placed
beside the track where the siding's dead end now is, moves about 4 m east; one building may be dropped from
`data/howard_dempster_buildings.csv` (id 744752813, beside a passing track). Until that build the committed scene
shows the 24.23 mi tower standing in the siding and the Winthrop Harbor substation close against the dead end.

**Crossing protection** (`SceneCrossing` has a kind; `tools/cera_tracks.py` `crossing_protection`, used by
`tools/build_scene.py`; drawn in `src/sim.cpp`). Every level crossing had automatic gates with flashers. The maps give
88 crossings their protection as of January 1963: automatic gates at 67 (three models), an automatic wigwag at 16, flashers
without gates at 2, a watchman's gates at 1, an illuminated sign at 1, none at 1. A wigwag of 1963 was a wigwag in 1950
(none was installed new so late), so the nine wigwag crossings the model has are given wigwags: Park Avenue West, Old
Elm Road and Westleigh Road (map 3, printed page 176), Golf Road at Waukegan (map 25, p. 186), Beach Road, 33rd
Street, Lebanon Avenue and 29th Street at Zion (map 7, p. 178) and Six Mile Road (map 11, p. 180); and Broadway at
North Chicago (map 6) and County Line Road north of Kenosha (map 10) flashers without gates. A crossing takes the
mapped crossing of its own name within 250 m, or else the nearest within the reading's uncertainty; the other 73 keep
their gates, 46 because the maps give them gates in 1963 and 27 because the maps as read do not show them. The wigwag
is the generic kind: a mast with the crossbuck at its top, a bracket arm towards the road and a red banner with a lamp
hung from it, swinging while a train holds the crossing. Cars stop for it as for a gate. ASSUMED: that the gated
crossings of 1963 had gates in 1950 (some will have had wigwags or flashers then), and the wigwag's make and look (no
drawing or photograph of a North Shore one was found). The scene was not rebuilt: until it is, every crossing still
shows gates. The next scene build writes the kind as a sixth value of each crossing; `python3 tools/cera_tracks.py
--crossings` prints what it will write (checked against the committed scene's 84 crossings: 73 gates, 9 wigwags, 2
flashers).

**Found and not changed.**
- *Level crossings the model does not have.* 32 of the 88 mapped crossings have no crossing in the model, most because
  today's map has a bridge, a closed street or a renamed one there: Crawford Avenue, Oakton Street and Main Street
  (map 1), Lake Cook Road (map 2), Deerfield Road (map 3; the model has a road bridge), 22nd, 19th, 18th and 16th
  Streets at North Chicago (map 6), 12th and 11th Streets, Dugdale Road and Ridgeland Avenue at Waukegan (map 25), 31st,
  21st and 18th Streets at Zion (map 7), Tobin Road and 91st Street (map 8), 73rd, 64th and 63rd Streets at Kenosha
  (map 9), the Kenosha Country Club's road, 17th, 15th and 13th Streets, Lindermann Avenue and Osborne Boulevard at
  Racine (map 10), Three Mile Road, Five Mile Road and a crossing north of Six Mile Road (map 11), Ryan Road and a road
  north of Oak Creek station (map 12). They are in `data/cera107_track.json` with their places and protection.
- *State Highway 31 at 73.83 mi* (Campers Road, map 11): a level crossing with automatic gates and flashers in 1963; no
  bridge is drawn. The model's level crossing there is right for 1950 as far as the maps go.
- *Deerfield Road and Briergate* (map 3): the maps put Briergate station at Old Deerfield Road (the timetable's 27.14
  miles agrees) and show Deerfield Road as a gated level crossing; the model has Briergate's platforms 250 m north and
  Deerfield Road on a bridge. The Briergate Siding (west of the southbound main north of Old Deerfield Road) waits on that.
- *The Skokie Valley stations stood south of their roads* (maps 1 to 3, with the timetable's miles): the model has them
  about 250 m north of the timetable's places. Edison Court is drawn south of Washington Street and Great Lakes
  (Downey's) south of the Buckley Road underpass.
- *The single track from Austin Avenue to Oklahoma Avenue* (map 13, printed page 181; Employee Time Table No. 58): the
  two tracks became one from 89.54 to 90.02 mi, over the Kinnickinnic River and two railroads, with an absolute signal
  at each end (those two signals are placed). The model has two tracks there: its bridges, ground and trains all take
  two tracks north of Howard Street, and one track would also need the trains to meet at its ends.
- *The Milwaukee terminal* (map 27, printed page 187): five stub tracks, a crossover between tracks 4 and 5 taken out
  in 1951, a scissors crossover in the throat and the Lower Yard's team tracks, measured off the map in the file. The
  model still has the two main tracks to the bumpers.
- *Sidings and spurs.* 22 sidings and 67 spurs are in the file with their sides, dates and places (good to 25 to 100 m).
  Only the passing tracks were laid: the industries' own buildings are not in the model and the side tracks drawn are
  today's map's.
- *A road bridge over the line at 29.3 mi* (map 2, taken as Skokie Highway) is not in the model.

**Checks so far** (after the signals; nothing was tested after the passing tracks or the crossing protection: testing waits for the publish).
Quick tests 242,418 checks, 0 failed. Driven both ways: Howard to Dempster (`segment 15 16`: 82,700
checks, the 32 known failures under the bridge at Howard Street and no other), Dempster to North Chicago Junction
(319,333, 0 failed), North Chicago Junction to Kenosha (274,232, 0), Kenosha to Racine (157,803, 0), Racine to Harrison
Street (304,845, 0). The regenerated scene differs from the one before in the signal table and its count only; the
Evanston line's scene has no signals of this kind and was not made again.

## The 'L''s switch towers: the facts for sixteen of them (0.2.64)

The owner: "model all relevant switch towers along the line with glass windows and lighted interiors as appropriate",
then "all the el towers and towers up the lines we run". This section is the research for the 'L''s towers other than
Tower 18 (above) and the Loop and South Side towers kept in `data/switch_towers.json`: no code, no build, no tests.

- **What is written.** `data/switch_towers_l.json`: one record a tower in the schema of `data/switch_towers.json`
  (place, what it stood on, plan, storeys, eaves, roof, cladding, colours, windows by side, stair, door, machine,
  whether its room was lit in 1950, sources, a confidence from 1 to 4, and a list of everything ASSUMED). Two fields
  are added: `model_hint` (the place along this model's own line, in metres from the south end and metres to the right
  of our line) and, for 43rd Tower, `annex` (the low room against it).
- **The towers, all standing in June 1950** (dates from chicago-l.org's tower pages unless said):
  North Water Tower (1908, closed 1956), Chicago Tower (1900, to 1961), Armitage Tower (1943, cast concrete, stands),
  Clark Junction tower (1907, replaced 1976), Montrose Tower (1900, to 1951-52), Wilson Tower (1900, to 1998),
  Lawrence Tower (about 1922, to 1961), Granville Tower (about 1922, to 1975), Howard Tower (the plant of 1923, at the
  north end of the southbound platform), Linden Tower on the Evanston line (brought from Western Avenue in 1914,
  closed 1993), 17th Tower (1943, stands), Indiana Tower (1907, over the platform canopy), 43rd Tower (1907, out of
  use since 1 August 1949 and so dark at night), Market Tower on Lake Street (1895, kept for the river bridge's
  signals), Market Tower on the Metropolitan (1904), and the Metropolitan's bridge tower on the west bank ("West Shore
  Tower", marked probable and optional: a bridge tower).
- **Sources.** chicago-l.org (Graham Garfield): the tower pages (operations/towers/north_water, chicago, armitage,
  clark, montrose, wilson, lawrence, granville, 17th, indiana, 43rd, market-lake, market-met), the station pages for
  Howard, Chicago, Clark, Granville, Indiana and Merchandise Mart, the yard pages for Howard, Linden and Wilson, and
  "On the Matter of 'L' Interlockings" by Kendrick Bisset and Art Peterson (machines and lever counts from the 1945
  inventory). Photographs looked at, none committed: North Water on 14 July 1950 (Barney L. Stone, colour), about 1930
  and 26 September 1944; Chicago on 6 April 1946 (William C. Hoffman, colour) and in 1900; Armitage in 2001-03 and
  its panel on 21 July 1951; Clark about 1912, about 1913, on 20 June 1966 (Jeffrey L. Wien, colour) and in 1976;
  Montrose in the mid-1910s and from the ground before 1948; Wilson in 1914, 1971 (the Historic American Engineering
  Record's, small copies) and 1996; Lawrence (CTA, before 1963); Granville in 1968 and 1971; Howard in 1957-58
  (Allen T. Zagel, colour) and from the air in 1962; Linden in the 1920s, 1964, 1969, 1975, 1989 and 1991; 17th in
  2002-06; Indiana in 1910, the 1940s and the mid-1950s; 43rd on 21 June 1954 (George Krambles, colour); the Lake
  Street Market Tower in spring 1951 (CTA, two); the Metropolitan's (CTA, before 1957; Stanley Kubrick, 1949) and its
  bridge tower about 1905. The later ones are on thetrolleydodger.com (David Sadowski) and chicago-l.org. Today's map
  (OpenStreetMap) for the two towers that stand (ways 210318630 and 1326368622), the platforms and the old tracks.
- **Places.** Beside the driven line each tower's latitude and longitude are set AGAINST THIS MODEL'S TRACK (so many
  metres from the nearest track's centre line at a stated distance along the line), since the model's rails lie one to
  several metres from today's map's; where it stood in life and how far that is uncertain (8 to 40 m along the track)
  is in each record's `place_note`. No measured plan of 1950 was found for any of them, and the county's air
  photograph of 1938 is too coarse to show a tower.
- **ESTIMATED** from the photographs against cars, doors and windows: every plan and height. **ASSUMED**, and listed
  tower by tower in the file: sides no photograph shows; the colours of June 1950 wherever no colour view near that
  year was found (only North Water, Chicago, 43rd and the two concrete towers have one); Wilson Tower's form (the
  nearest clear view is of 1971); nearly all of Howard Tower's (one edge of one photograph); Chicago Tower's lower
  storey; North Water Tower's stair, which the views of 1930, 1944 and 1950 show three ways.
- **Left out, and why.** Tower 22 (1955) and every junction made after June 1950; 13th Tower (in the subway);
  Market & Madison Tower (down with the stub in 1948); 42nd Place tower (closed 1 August 1949, beyond the drawn
  track); towers on track the model does not draw (59th, 61st, Stewart, Marshfield, Damen, Pulaski, St. Louis,
  Gunderson and the terminals). The two "towers" a track map of 1947 marks at Lower Wilson have no record: no
  photograph, no place to better than 30 m, and nothing on whether they stood in 1950.
- **Found in passing, not changed here.** The North Water stub's turnout is laid facing south (off the main line at
  10,580 m, curving north-east); in life it faced north, its points by the Merchandise Mart station's south end (the
  views of 1944 and 1950). The third track's end at 43rd is laid at 43rd Street; the photograph of 1954 puts the
  junction some 150 m north of the station. At Howard the model's two southbound tracks are 5 m apart where the tower
  stood between them; at 17th Street the model's southbound track runs through the standing tower's outline.

## The North Shore Line's switch towers, Howard Street to Milwaukee: the facts for six of them (0.2.64)

Research only: `data/switch_towers_nsl.json` holds one settings record for each interlocking tower that stood on or
beside the Skokie Valley route in June 1950, in the schema of the switch-tower model (`data/switch_towers.json`).
Nothing reads the file yet and nothing is drawn; each record names its sources and lists what is ASSUMED.

- **What was built for the Skokie Valley Route (1925-26): three brick towers to one design.** Dempster Street
  (a 24-lever mechanical plant for the rapid transit terminal), Skokie Junction, later Tower KO (31 levers, all
  electric, the North Western's Lake Bluff cut-off) and South Upton (55 levers, all electric, the Mundelein
  branch's crossing of the North Western and the wye's switches). A brick box 12 ft by 25 ft (3.7 m by 7.6 m) on a
  concrete base, a band of windows right round the upper floor (nine lights on a long side, five on a short one),
  a cast-stone sill course, and a flat roof standing 1.2 m out all round: the manner of Arthur Gerber's Dempster
  Street station. Sources: the company's own photographs of February to June 1926 (Illinois Railway Museum,
  Strahorn Library, irm-cta.org: Skokie Valley parts 2a and 4b, "Control Tower" and "Skokie Valley Construction";
  low resolution, not committed); CERA Bulletin 107, pages 13, 19, 71 and maps 1, 3 and 18; Railway Signaling, June
  1938, "North Shore Installs Automatics" (jonroma.net), which names the three plants, their levers and draws them
  on a track diagram; chicagorailfan.com's lists of interlockings; the Lake Forest-Lake Bluff History Center's
  photograph of KO in its last years; R. H. Young's view of 1960 at South Upton (The Trolley Dodger). Sizes are
  MEASURED on the 1926 photographs by the brick courses (57 courses, 3.85 m, base to sill course) and agree with
  the roof on the 1961 air photograph at South Upton (9.4 m by 6.3 m).
  - *Dempster Street* stood in June 1950 (a page on Gerber's works had it still standing about 2000); CERA's map
    marks it "removed" because the plant was gone by 1963. ASSUMED shut and dark in 1950: the 'L' trains it served
    stopped on 27 March 1948 and their tracks came out in 1951; the day the plant closed was not found. Its place
    is the map's, good to 40 m.
  - *Tower KO* is put WEST of our tracks, in the wedge between them and the North Western's cut-off, 225 m south of
    the diamond, where the 1946 air photograph shows a dark roof of the right size 9 m from our line's middle.
    CERA's map draws its symbol east of the line; the 1938 diagram, the company's view of April 1926 looking north
    and the close views (a track along the east side, the door on the sunlit south end) all put it west.
  - *South Upton* stands 358 m from the main line, south of the branch and 20 m east of the North Western, placed
    from the 1961 air photograph. The frame tower of 1906 beside it in early 1926 is taken as gone.
- **The Wisconsin towers were the electric line's own frame towers at the steam roads' crossings**, all three
  worked by North Shore men (chicagorailfan.com), with a manual block between them in 1950 (CERA, p. 69).
  - *Ryan* (the North Western's freight line, beside Ryan Road): a tall narrow frame tower with a hipped roof and
    an outside stair on its west side; the company's photograph no. 122 of about 1923 and R. G. Benedict's of 1962
    (CERA, p. 45). ESTIMATED 3.4 m square, eaves 6.2 m up. Between the two views the upper windows were reduced;
    ASSUMED done with the plant's rebuilding in 1942, so 1950 follows 1962. Colours not known.
  - *Racine* (the Milwaukee Road's Racine & Southwestern line, south of the 17th Street stop): the Sanborn map of
    1933 gives a two-storey frame building 6.2 m by 4.5 m east of our tracks and south of the Milwaukee Road's, with
    a one-storey shed south of it; mechanical plant of 1909. No photograph was found (the museum's "Racine Tower
    No. 117" is a gate tower at Washington Avenue), so everything above the plan follows Ryan: ASSUMED.
  - *Kenosha* (the North Western's line to Rockford, 78 m south of 60th Street, not north of it as the map fit
    had it): made automatic in 1947-48, a man kept there for the manual block. No photograph was found; the air
    photographs of 1937 and 1956 show a small building in the crossing's north-west angle, taken as the tower.
    Its form is Ryan's: ASSUMED throughout, confidence 1.
- **No tower in 1950** (each from the track maps of CERA Bulletin 107, none of which marks one, and as said):
  North Chicago Junction (hand-thrown switches and a full stop; the 1938 article counts three interlockings between
  Howard Street and North Chicago and leaves this stretch unsignalled; the company's views of 1926 show only the
  platforms); the Milwaukee terminal's throat and Harrison Street (maps 26 and 27: no tower, no power switches);
  South Upton Junction and Green Bay Junction (worked from South Upton Tower); the stretch of single track south of
  Harrison Street (absolute automatic signals at its two ends); Lake Bluff (the tower "erected in the station area" was for the
  Eucharistic Congress of 1926). Howard Street's plant is the 'L''s.
- **Not looked into:** the crossing watchmen's gate towers (Racine at Washington Avenue and on West Boulevard,
  Dundee Road, Deerfield Road and others in the company's photographs of 1923-26), which are not interlocking
  towers; and the steam railroads' own towers near our line that had nothing to do with it (the North Western's
  Valley at Northbrook, the Milwaukee Road's in the Menomonee valley under the 6th Street viaduct).

## The standard readout while the High-vis HUD is up (0.2.64)

While the High-vis HUD is on (it has the time, the next stop, the next signal and the next speed restriction) the box at
the foot of the screen shows only the speed, in the High-vis HUD's figure size (40 px), and the power and brake bar. With
the High-vis HUD off it is the whole readout as before (the owner's instruction, 22 December 2026). The rows are still
filled in while hidden, so the page's own checks read them as before. `web/index.html` (`#hud.slim`), `web/electroliner.js`.

## Switch towers: one model drawn from settings records, and twenty-five towers set out clear of the tracks (0.2.64)

The owner: "model all relevant switch towers along the line with glass windows and lighted interiors as appropriate",
then "all the el towers and towers up the lines we run". Tower 18 had its own model (above). This is that model made
general, the records it is drawn from, and every tower of the three record files set out in the world.

- **The model** (`src/switch_tower.cpp`, `src/switch_tower.h`). One tower drawn from a row of settings
  (`struct SwitchTower`): a rectangle of one or two storeys (the lower one may be smaller, the room overhanging it on
  brackets or on a concrete shaft) in wood, sheet metal, brick, concrete or stucco; a roof hipped, gabled, flat or of one
  slope, seamed or plain; the upper windows cut through the walls, each with reveals, casing, sashes and CLEAR GLASS in
  the section's own mesh (the depots' and Tower 18's glass), so that the room shows through; the lower storey's windows
  dark panes; doors; a bay; a band and sill course; an outside stair, straight or turned; a stovepipe or brick stack;
  awnings; a lean-to or a one-storey room against a side; a name board. It stands on planking over floor beams run to
  the 'L' track's girders, on brackets off the structure's side, on a concrete base in the ground (with a basement's
  windows where it is high), on legs over a platform's canopy or the ground, or on a platform's own deck. Inside: an
  interlocking machine against the wall toward the track (a desk-high case of small levers, a frame of tall levers, or
  the cabinet with a track diagram of the 1943 towers), a stool, a desk, a stove under the pipe, lamps hung from the
  ceiling. Every face of the room is a surface its lamps light (a normal of length 2 and the lamps' threshold in the
  alpha, `gfx.h`), as Tower 18's is; a lamp or two on goosenecks outside light what is under them. A tower not manned
  in 1950 (`lit_at_night: false`: 43rd, Dempster Street) keeps its room and stays dark. Far off (beyond 1,665 m) a
  plain form is drawn: the masses, the roof, the upper windows as panes that light at dusk. Triangles, near: 1,347
  (Granville) to 2,648 (Wilson), of which 14 to 56 are glass; far: 38 to 100. (Tower 18: 3,855 and 66.) ASSUMED for
  every tower: the furniture and where it stands, the room's colours, the steel under a tower on the structure. No
  texture, no figure.
- **The records** (`data/switch_towers.json` for the Loop and the South Side, `data/switch_towers_l.json` and
  `data/switch_towers_nsl.json` from the two sections above; every `data/switch_towers*.json` is read). One record a
  tower: `name`, `line`, `stood_june_1950` (a "no" is left out), `built`, `gone`, `lat`, `lon`, `place_note`, `side`,
  `standing_on` (structure, cantilever, ground, canopy, posts, platform), `floor_above_rail_m`, `plan_m` (across the
  track, along it), `storeys`, `eaves_m` (above the lower floor), `roof` (`kind`, `pitch_deg`, `overhang_m`, `cover`,
  `colour`, `ridge`, `falls`), `cladding`, `colour`, `trim` (colour words, or red, green and blue from 0 to 1),
  `upper_windows` and `lower_windows` (a count for each side, `sill_m`, `head_m`, `kind`), `bay`, `stair` (`from`,
  `runs`, `outside`), `door` (`storey`, `side`), `chimney`, `awning`, `sign`, `machine` (`kind`, `levers`),
  `lit_at_night`, `sources`, `confidence` (4 measured or several clear views, to 1 no view), `assumed`, `estimated`,
  `note`. Added for the model, all optional: `upper_floor_m` (the room's floor above the lower one);
  `upper_layout` and `lower_layout` (for a side, each opening's `at_m` from the wall's left end as seen from
  outside, `width_m`, `sashes`, and its own `sill_m`, `head_m`, in place of an even row); `front` (the side the
  machine stands against); `facing_deg` (the bearing of the tower's own north where the track beside it does not give
  it, or "bearing N" in `long_axis`); `s_m` and `offset_m`, or `model_hint`, a place along this model's own line and
  to the right of it, which holds where it and the latitude and longitude disagree; `shift_m` (`east`, `north`, or
  `own_east`, `own_north` in the tower's frame, and `why`: a move made to clear a track); `placed: false` with
  `placed_note` (the record kept, nothing drawn); `lower_door`; `door.at_m`; `chimney` as `kind`, `east_m`, `south_m`
  or `at`; `shed` (a lean-to: `side`, `at_m`, `width_m`, `depth_m`, `height_m`); `annex` (a one-storey room:
  `side`, `length_m`, `width_m`, `height_m`, `windows`, `in_plan` where `plan_m` takes it in); `deck_m` (how far the
  planking reaches beyond each wall) and `deck_rail` (the edges railed); `base` (`above_ground_m`, `windows`);
  `colour_upper`, `sash`; `lamps_outside`; `fitted` (what the fitting pass changed in a record, and why).
- **Setting out** (`tools/build_switch_towers.py`, `make towers`; writes `src/gen/switch_towers.cpp`; a second or
  two, no downloads; run it without LINE and again after any change to the route, the side tracks or a record). Each
  tower's place is its latitude and longitude by the route's projection (`build/route_meta.json`). Its own "east" is
  the way along or square to the nearest track that lies nearest east, so its sides can be named by the compass; the
  nearest track is sought among the route's track and those beside it, the southbound line round the Loop and every
  side track (`src/gen/branches.cpp`, followed as the cubic the game draws). The rail level is that track's. Its
  section on each line follows the side tracks' rule, so a tower is drawn in the main line's world and the Evanston
  line's wherever its section is (Linden Tower in the Evanston line's only; the North Shore's six in the main
  line's only). A deck on the structure is fitted to the tracks round it (kept 1.45 m from a centre line; a railing
  only on an edge 2.85 m or more from one), and a lamp on a wall a track passes within 3.3 m is hung above the cars
  or left out. A record need give little: what it leaves out is set to what is usual and PRINTED tower by tower
  ("set by this tool": for nineteen towers the room's floor, taken 2.5 to 2.95 m under the eaves; for eight no
  machine was recorded and a desk-high one of 12 levers is drawn). `src/world.cpp` calls `switch_towers_build`
  beside `tower18_build`.
- **Tower 12** (Van Buren Street and Wabash Avenue; 1897, out of service 1 November 1963, down about 1969).
  SOURCED (chicago-l.org's tower page): two storeys inside the junction, west of the southbound straight track; belt
  course, hipped roof, a stovepipe, a door at track level, an outside stair, hand levers. From K. L. Manaugh's
  colour view of 13 May 1942 (from a building east of Wabash) and Jerry Appleman's of June 1964 (from Van Buren
  Street): ESTIMATED 2.8 m by 6.8 m, room floor 2.9 m, eaves 5.4 m (two oil drums, men and a car beside it give 37
  pixels to the metre in 1964); the windows of the east and west sides; brown walls, near-black trim and a grey
  seamed roof AS IN 1942 (by 1964 it was cream and green). ASSUMED: the north end, the stair's place (no view shows
  it: hung off the north end of the west side), 20 levers, the awnings up. The junction drawn is today's (with the
  track of 1993 across the triangle the tower stood in): the tower stands in what is left of the triangle, MOVED
  0.65 m south of the triangle's middle for its stair to clear the curve from Van Buren Street.
- **Tower 8** (Van Buren and Wells Streets; 1897, closed 11 October 1955). SOURCED: "a two-story affair set south of
  the junction, cantilevered off the elevated structure". From the views of 1937 and the 1940s looking west:
  ESTIMATED 2.6 m square below, the room standing out 0.7 m toward the tracks on brackets, room floor 3.1 m, eaves
  5.6 m, a steep straight stair up the east side to a door. ASSUMED: the south and west sides, the lower door on the
  west, dark green with white trim (the views are not in colour), 16 hand levers. It stands at the place
  `tools/tower8.py` gives (TOWER8) and takes the place of the plain stand-in drawn with the junction
  (`build_tower8` in `src/world.cpp`, taken out).
- **Harrison Junction tower** (Harrison Street and Holden Court; 1902, down soon after 1964). SOURCED: in the gore
  between the track to the Congress stub and the southbound main track (text; the diagram of 1913). From the view of
  about 1925 looking north and Thomas H. Desnoyers's of 22 July 1949 from State Street: ESTIMATED 3.0 m by 3.25 m,
  room floor 3.2 m, eaves 5.5 m, a gabled roof, sheet metal, three windows south, one west under an awning, a
  landing at the north-west corner and one flight down to the north, a boarded enclosure under the landing (drawn as
  a lean-to). ASSUMED: the east and north sides, light grey with white trim (not a colour view), 10 hand levers, that
  it was manned after dark in 1950. Its west wall is 2.2 m from the stub track's centre line as drawn. The switch to
  the stub and the diamond south of it are not laid in the model; the signal on its west wall is not drawn.
- **Roosevelt Tower** (the 12th Street tower of 1907, closed 21 January 1963). SOURCED: "a small, two-level wooden
  building located at the south end of the 12th Street station southbound platform", staffed 6 a.m. to 1.15 a.m. in
  1913. NO VIEW OF THE TOWER WAS FOUND (two views of 1963 and 1966 look north along the platform from its upper
  floor, it seems): its whole form is ASSUMED, confidence 1: 2.6 m by 3.6 m, a hipped roof, dark green as the
  platform's fittings in 1966, an outside stair up its west side, a lean-to on its north side, 8 levers. The model's
  southbound platform is some 80 m shorter than the platform of 1950, so the tower stands at the modelled
  platform's end, about 50 m north of its true place.
- **The other twenty-two records fitted** (each change is written in the record's `fitted` list, with its reason).
  *West Shore Tower* (the Metropolitan's bridge tower, "probable" and optional) is NOT PLACED: the model's four
  tracks at the bridge's west end are 4.2 to 4.3 m apart with no room between the pairs. *Howard Tower* stands on
  the model's island platform 38 m south of its record's place, the northernmost point where a tower 3.0 m wide
  clears both southbound tracks. *Indiana Tower* is moved 11.9 m west and 1.6 m north onto the end of the inbound
  platform as drawn, clear of the Kenwood track, which in the model runs on past the platform's end. *Market Tower
  (Lake Street)* 0.53 m south; *Wilson Tower* 0.03 m west; *17th Tower* stands by its `model_hint`, west of the
  southbound track (3.5 m from the standing tower's place on today's map, which the model's track runs through);
  *Montrose* and *Lawrence* by theirs, 2.0 m from their latitude and longitude. *Lawrence Tower*'s cornice is 0.2 m,
  not the 0.5 m estimated, for a cabin between tracks 6.9 m apart. *Wilson Tower* is drawn as its record's note has
  it, a two-storey tower 8.5 m long and a one-storey room against its north end. Of the North Shore's six, *Tower
  KO*, *Ryan* and *Racine* are moved 1.7 to 1.8 m so that the wall toward the track stands where the `place_note`
  has it (5.0, 4.5 and 4.3 m from that track's centre line; `offset_m` had been laid off from another line), and
  *South Upton* 3.8 m south, its north wall 4.5 m from the branch's track as drawn. Not drawn: the stair and door
  of the two concrete towers of 1943 (17th, Armitage: their records put the door at a storey of the shaft, which the
  model draws blank) and Indiana's stair up through the canopy. Clark Junction's wedge-shaped plan is drawn as its
  mean rectangle.
- **Clear of every track** (`tools/check_switch_towers.py`, run by `make towers`). Each part of each tower (deck,
  railings, lower storey, band and upper storey, eaves, stair, awnings, lamps, lean-to, legs, base) against the
  nearest centre line of any track drawn: within a car's height (above the ties, under the tallest roof, 3.84 m
  over the rail) nothing may stand nearer than a train's side (1.50 m), the swing of a car on the curve there and
  0.45 m of room; a deck at the ties' level keeps 1.30 m off, a platform's deck 1.55 m. All twenty-five are clear.
  Least room beyond a train's side: 43rd 0.47 m, Indiana 0.46 (a leg), 17th 0.93, Roosevelt 0.45 (its deck is the
  platform's own edge line; its wall 0.54), Harrison 0.62, Tower 8 1.04, Tower 12 0.46 (the stair, by a curve of
  35 m radius where a car swings 0.60 m), Market (Metropolitan) 2.18, Market (Lake Street) 0.46, North Water 0.90,
  Chicago 0.60 (a leg), Armitage 1.27, Clark 1.96, Montrose 0.66, Wilson 0.47, Lawrence 0.47 (its eaves), Granville
  0.57, Howard 0.48, Linden 6.42, Dempster Street 2.57, KO 3.41, South Upton 2.89, Kenosha 4.72, Racine 2.67, Ryan
  2.88.
- **Not right, and known.** Roosevelt Tower's form is a guess, and its place 50 m off. Tower 12 keeps the colours of
  1942 because that is the nearest colour view before 1950; when it was repainted is not known. The 'L' towers'
  colours of 1950 are mostly ASSUMED in their records (Wilson, Lawrence, Granville, Howard, Linden and Clark were
  photographed only earlier or later). A ground tower between tracks that the model carries above the ground
  (Lawrence is one) has its concrete base stopped 1.2 m under its recorded ground rather than run down to the model's.
  The platform edge at Indiana is 0.6 m from the Kenwood track's centre line as drawn (the station's, not the
  tower's). Photographs were looked at and none is committed.
- **Checks.** The picture tool builds; the two sources compile for the web as objects with nothing undefined but the
  game's own symbols, and the generated rows are plain data. Every tower was rendered by day and at 9 p.m., and
  those with photographs beside them. No tests, no web build and no scene build were run for this.

## Road vehicles of about 1946-50: every kind modelled anew (0.2.64)

The road vehicles were boxes: a sedan that was a low wide slab with a cabin on it (it read as a car of the
1970s), and a pickup, tractor, dump truck, fire engine and bus that were each three or four boxes (the owner:
"the existing model just looks so terrible", then "generate new models for all vehicle types that are more
realistic for a 1940s-1950 style"). All of them are now built in `src/traffic.cpp` from sections across the vehicle
(`loft`: a half-width and a height at each of three to seven levels, at each of a few places along it), with
mudguards standing out from the sides (`mudguard`), glass set on the faces (`pane`) and the lamps as faces that
light after dark. No vehicle is any one maker's: the forms are the ones the makers' cars and trucks of 1946-50
had in common, drawn from general knowledge of them and not from a drawing or a photograph, so every dimension
below is ASSUMED. Colours are as before. Lengths are as before (each within its `V_HALF`, which the spacing in
the traffic uses), so nothing in how the traffic runs has changed.

- **Sedan** (six colours; also every parked car, through `car_emit`): a tall bonnet narrowing to its nose, a
  bright grille across the foot of the nose, front mudguards with blunt fronts carrying the headlamps, a rounded
  cabin set back with a windscreen in two panes and two windows each side, the back falling away to the bumper (the
  "torpedo" back of the first postwar years), rear mudguards standing out, red tail lamps. 4.84 m long, 1.9 m over
  the mudguards, 1.63 m high. 386 triangles (it was 342), 636 vertices (564): kept near the old count because
  the parked cars are baked into the scene by the thousand.
- **A cab and bonnet shared by the pickup and the trucks** (`truck_front`, in a pickup's own size and scaled up
  1.2 to 1.25 times for the heavy trucks): a rounded bonnet with three bright bars across its nose, mudguards
  with the headlamps in their fronts, a rounded cab with a windscreen in two panes, door windows running forward
  to the windscreen's posts, a small window in the back wall, running boards.
- **Pickup**: that front, and a stepside bed (an open box with a wooden floor and a tailgate) with the rear
  mudguards outside it. 5.3 m long as before, which is a long bed for a half-ton of the time. 470 triangles (364).
- **Tractor and semi-trailer**: that front at 1.25 times, a frame and coupling plate behind the cab, and a van
  trailer of aluminium sheet 10.7 m long, 2.44 m wide and 3.72 m high, its front corners rounded off in plan, a band
  of the tractor's red along it, legs to stand on, two axles. Wheels where they were. 682 triangles (580).
- **Dump truck**: that front at 1.2 times; a steel body with ribbed sides, its front wall standing up above
  the cab and a shield reaching forward over the roof; shown loaded; one rear axle with double tyres (it had two
  rear axles: a town's two-axle truck of four or five yards is ASSUMED). 530 triangles (460).
- **Fire engine**: a pumper with an open cab, as many city pumpers still had: no roof or doors, a framed
  windscreen standing on the cowl with the red lamp on top of it, a bench seat; the pump amidships with a bright
  panel each side; the hose bed behind, the hose folded in it; a wooden ladder hung along the right side and two
  lengths of black suction hose along the left; a step across the back. (The old one had a closed cab and a ladder
  laid flat on its roof.) 586 triangles (532).
- **City bus**: the rounded transit bus of the 1940s: both ends rounded in plan, the roof rounded across and
  falling a little to each end, a windscreen in two panes with a pane round each corner, the lit destination
  sign over it, a row of windows each side, a front door ahead of the front wheels and an exit door behind the middle
  on the right, two small windows behind. The six paints (`bus_paint`, and the plain green and cream) keep their
  colours and their levels: 0.45, 0.70, 1.45, 1.58, 2.55 and 3.00 m, and the roof. 404 triangles (340 and 364).
- **Police car**: the sedan in black with white doors and the red lamp on the roof, as before. 402 triangles (390).

The headlamps' glow after dark and the flashing red lamp are drawn where the new models have their lamps
(`V_LAMP_X`, `V_LAMP_Y`, `BEACON_AT_POLICE`, `BEACON_AT_FIRE`). The wheels have ten sides (they had twelve) and
no inner face.

**Left out:** the makers' own shapes (nothing here is a Chevrolet, a Ford, a White or a General Motors coach);
lettering and numbers; the fire engine's bell, siren and crew; two-tone paint; any vehicle older than 1946, though
in 1950 a good share of the cars on the street were of the 1930s.

## The high-tension towers drawn to the company's cross-section: two forms (0.2.64)

Asked: "make high tension towers accurate to drawing I provided. their struts are a bit different. I'm not sure what the
drawing depicts exactly because it has two sizes of tower". The drawing is the power company's "Cross Section of Skokie
Valley Route" (the owner's file, not committed; the source of the 27 ft 6 in bridge in 0.2.34).

- **What was wrong.** Every tower was one generic form 30 m (98 ft) high: four legs tapering in straight lines from the
  base to a top 1.1 m square, five equal panels of crossed diagonals, three plain beams for arms 4.6 and 5.6 m long each
  side with a brace to a point above. The insulator strings did not show at all (they were drawn with the wire's two
  strips, which have no width when the wire hangs straight down).
- **What the drawing shows.** Looking north, west on the left, along a dimension line: 12 ft 3 in (P.S.Co.), 33 ft 6 in
  "existing trackage" (C.N.S.&M.R.R.Co.) with a catenary bridge over it, a strip for the first tower (its label cannot be
  read on the scan; it measures 18.8 ft, taken as 19 ft: the tower's feet stand on its two ends), 31 ft 6 in "proposed
  trackage", then the second tower in a strip of 39 ft 1 in. So the two sizes are the two tower lines: the first beside
  our tracks with the bridge's east end fixed to its west side, the second east of the ground kept for two more tracks.
  They are one family: the second is the first on a body 15 ft longer (its lowest arm stands where the first's middle
  arm does).
- **The scale.** The three dimensions that can be read measure 165, 154 and 191 pixels for 33 ft 6 in, 31 ft 6 in and
  39 ft 1 in: 4.93, 4.89 and 4.89 pixels to the foot; 4.90 taken (6.2 cm to the pixel, so every figure below is good to
  about a quarter of a foot). Heights are from the ground line at each tower's foot; the rail is drawn 1 ft 5 in above it.
- **Scaled from it, the first tower** (the form of `TOWER_FORMS[0]` in `src/world.cpp`): 91 ft (27.8 m) to its top. A
  base 19 ft square; the legs taper in a straight line to the lowest arm at 58 ft and run on parallel above it, a shaft
  4 ft 10 in square in six panels of 5 ft. Arms at 58, 73 and 88 ft, the foot of each level, an upper member rising from
  its tip to the shaft one panel up; the middle arm reaches 14 ft 11 in from the tower's middle, the other two 11 ft 4 in.
  Over the top arm a cap 3 ft 7 in high with a flat top 12 ft 6 in wide, the top arm's upper members rising to its two
  ends, and inside it a W of four members down to the shaft's corners. An insulator string 6 ft 6 in long under each
  arm's tip. Level members at 6 ft 10 in, 21 ft 10 in, 34 ft 2 in, 44 ft 2 in, 51 ft 9 in and at the lowest arm, crossed
  diagonals between each and the next (the lowest pair, from the feet, cross flat and low because that panel is 19 ft
  wide and under 7 ft high) and in every panel of the shaft; in the second and third panels a lighter level member a
  little under the crossing (at 14 ft 1 in and 27 ft 6 in); in the lowest three panels a centre post from the level
  member above down to the crossing.
- **The second tower** (`TOWER_FORMS[1]`): 106 ft (32.3 m). The base measures 18.4 ft (5.7 m taken); the lowest arm at
  72 ft 8 in, the others at 87 and 102 ft; the same shaft, arms and strings (the strings drawn a little longer, 7 ft 3 in,
  from a small hanger). Level members at 9 ft 3 in, 26 ft 9 in, 43 ft 8 in, 52 ft, 60 ft 2 in, 66 ft 10 in and at the
  lowest arm; lighter ones at 17 ft 4 in and 35 ft 1 in; a centre post down to the crossing in the lowest two panels, none
  in the third, and in the fourth a post standing on the level member below, up to the crossing. Its cap is 4 ft high
  with the same flat top, but the top arm's upper members rise to the top's middle and its ends stand free on a member
  each from the shaft's corners.
- **The conductors** hang at the feet of the strings: 51, 66 and 81 ft up on the first tower (15.6, 20.1, 24.7 m), 65,
  80 and 95 ft on the second (19.9, 24.4, 28.9 m); they were at 19.4, 23.6 and 27.8 m on every tower. Under each lowest
  string the drawing hangs a thin line 10 ft 10 in long with a dot at its end. It is read as the conductor at the middle
  of a span (ASSUMED: the drawing does not say), and the wires now sag by that much in a span of 500 ft (2.2 per cent of
  the span; 3.5 before), which keeps the first line's lowest wires 12.3 m over its own ground where they pass over a
  bridge on two masts (9.05 m over the rail). A longer span (a tower left out, or a line of today's map) sags as one
  of 625 ft (ASSUMED, to keep the wires off the bridges).
- **The bridge on the first tower** is as it was, its underside 8.35 m (27 ft 6 in) over the rail; its east end comes
  to the tower's west face where that now stands at the girder's height (1.8 m from the tower's middle, where the old
  straight taper had it at 2.2 m), which on the drawing is between the third panel's lighter level member and the level
  member above it. The curved brace under that end is kept (the drawing has none there; the company's photograph of
  1926 shows a bracket).
- **Which tower where** (`tower_kinds`; decided as the world is set up, from the list the scene builder writes, so no
  rebuilt scene is needed): the 255 towers of the line that carries the catenary bridges (flag 1, Dempster Street to
  Glen Flora) have the first form. Today's 138 kV line east of it is the drawing's second line: a tower standing 12 to
  45 m east of our track within 200 m of one of the first line's has the second form, and so has every tower its wires
  run on to without a break, so that a line does not change its towers where it leaves the strip: 285 towers, 231 of
  them beside the track from 20.6 to 39.1 mi (the line runs 9 to 11 m east of the Niles Center branch for a mile before
  it reaches the strip). The other 371 (the lines in Wisconsin, 324; the line beside the branch from the Niles Center
  yard to 20.5 mi, 25, and the canal line to Evanston, 22) have the first form: ASSUMED, nothing records theirs. The 12
  take-off gantries, the substations' frames and the catenary's own masts are as they were.
- **ASSUMED besides:** that the two faces along the line are braced as the face the drawing shows (the 1926 photograph
  of a tower with its bridge shows crossed diagonals, level members and a centre post on the face along the track too);
  that an arm is two foot members and two upper members meeting in a point at its tip, the usual form, the drawing being
  square on; the members' sizes (legs 0.22 m square, bracing 0.10 to 0.13 m, stouter than steel angles of the time, as
  before, so that a tower shows from a train half a mile off). Not drawn: ground wires (the drawing shows none; a cap
  with a flat top and two ends is where two would ride), the footings, the hanger at the second tower's strings.
- **Heights against what the model had and against the record:** 27.8 m and 32.3 m where every tower was 30 m. No
  published figure for these towers was found (the trade press on the company's 132,000 volt line of 1923 names "steel
  towers" and no size); the drawing's own scale is the only source.
- **Level of detail.** Near (to 1665 m), a tower as drawn: 868 triangles the first form, 916 the second (608 before);
  far, a plain one of three crossings in the body and two in the shaft on each face: 208 and 216 (320 before). The
  diagonals and level members are angles of two flat strips, the lighter members and posts single strips. From the cab
  at 27.0 mi with both lines in view the frame has 460,627 triangles where it had 456,491. A tower more than 1.5 km
  from the track is plain even near, as before.
- `tools/shot.cpp`: `TOWERFORM=file` counts each form's triangles and writes them out, from which the two towers were
  drawn square on over the drawing at its scale to check them member by member; it also lists the ground at each tower
  that carries a bridge against the rail (-2.6 to 1.0 m, mean -0.7).
- **Checked** with that overlay and with renders from the cab both ways at 27 mi, from beside the line at a bridge on a
  tower, and from the cab at 18.8, 21.0 and 62.2 mi. No tests run and no web build, as arranged; `src/world.cpp` compiled
  alone for the browser needs nothing from outside that it did not need before.

## The page's tab icon: the Electroliner, cut out (0.2.64)

The page had no icon of its own (the browser's blank one in the tab). The owner asked for "a small image of the
electroliner at a cinematic angle" with "clear alpha outside the train so it will overlay the background" (22 December
2026). Four files in `web/`, linked from the head of `web/index.html` with relative paths:

| file | size | what |
|---|---|---|
| `favicon.png` | 32 x 32, 2.1 kB | the browser tab (a tab strip at one device pixel to the pixel scales it to 16) |
| `favicon-48.png` | 48 x 48, 4.0 kB | |
| `favicon-192.png` | 192 x 192, 12.0 kB | a home-screen shortcut, a high-density strip |
| `apple-touch-icon.png` | 180 x 180, 8.4 kB | iOS, which shows no transparency: the train on the page's dark colour (#101214), 9% of the square clear all round |

- **The view.** The whole train from low and close before the nose: the eye 4.6 m ahead of the nose, 3 m to the left of
  the track's centre line and 1.1 m above the rail, looking back at a point 3 m behind the nose (the usual 55 degree
  field). The front car takes nearly nine tenths of the square's width and the three behind it run away into the rest,
  so the outline is whole: nothing is cut by the frame. The train is southbound on the straight of the North Side 'L'
  between Berwyn and Argyle (s 21,800) at 9.30 on a June morning: the sun, a little south of east and about 45 degrees up, lights
  the side we see and the round of the nose, and on the third rail the trolley poles are hooked down, so nothing stands
  up from the roof towards a wire that is not drawn. The headlight burns (it does by day in the simulator).
- **Five views were tried** and looked at scaled to 32 and 16 px: this one; the same with the nose alone in the square
  and the cars running off its edge (a larger nose, but the train then ends in a straight cut a third of the icon
  high, which shows the square the icon is meant not to have); from 6.5 m ahead and 4 m to the side, and from 5.5 m
  ahead and 4.8 m to the side (more of the side: the same cut, taller); the classic three-quarter view from 11 m ahead
  and 7 m to the side (the train twice as long as high: either small in the square or cut through the first car); and
  nearly head-on from 9 m ahead and 2.4 m to the side (a good square shape, but all nose: the side's green band and its
  windows, which say "train", hardly show).
- **The cut-out is worked out, not keyed.** The livery is green and orange, so any key colour would bite into it.
  `ELPIC_ALONE` (a new option of the renderer's picture mode, `tools/shot.cpp`; `Sim::alone` in `src/sim.cpp`) draws
  nothing but the player's Electroliner (bodies, interiors, trucks, gangways, glass), with no ground, track, wire, sky
  or haze, once on black and once on white. A pixel the train covers by the fraction a with colour C shows K = aC on
  black and W = aC + (1 - a) on white, so a = 1 - (W - K) and C = K / a: the true alpha and colour of every pixel, with
  nothing of either backdrop in it. The three colour channels give the same alpha to 1/255 (to 4/255 where the glow's
  layers lie over one another, each rounding on its own). All of the train is solid but
  one small place, 0.34% of it: the far cab window at the left edge of the nose, glass with nothing behind it from
  this eye, which is 66% opaque in the icon as it is in the simulator.
- **The headlight's glow.** The simulator draws a halo 1.15 m in radius round the headlight and a beam 48 m long. Both
  are light in the air, not train, and would lie outside the outline as a pale smear on a light tab. The renderer
  therefore draws the pair of pictures twice, with and without the glow of the lamps: the icon's alpha is the train's
  alone and its colour is that of train and glow together, so the lamp shines and the halo is kept only where it lies
  over the train.
- **Scaling.** The renderer has no anti-aliasing, so the picture is made 3072 px square (the train 1906 by 1693 px in
  it) and reduced by the plain average over each icon pixel's area, which is the exact share of the pixel the train
  covers. (A sharper filter was tried first and left a faint ghost of the outline two pixels outside it and specks of
  clearness inside: 54 such pixels in the 32 px icon. There are none now.) The averaging is done in linear light on
  colour premultiplied by alpha: the red stripes on the green then mix to the warm tan the eye would mix from them,
  not to the olive that averaging the stored values gives, and no dark or light fringe forms at the outline. Then a
  light unsharp mask on the small sizes (0.6 at 32 px, 0.45 at 48, none on the large ones). The two large files are
  reduced to a palette of 255 colours with per-entry alpha (k-means; the solid pixels dithered, the clear and the
  part-clear ones given entries of their own so that solid stays solid), a third of the bytes of the full-colour file.
  Nothing is drawn by hand. `tools/make_favicon.py` does all of it and writes the four files:
  `make build/shot && python3 tools/make_favicon.py` (it renders into `build/favicon/` if the pictures are not there; a
  fresh render gave the same four files byte for byte).
- **Checked** in Chromium (Playwright, the page served from `web/`): the four link lines are in the head, each file
  loads (200, image/png) and decodes at its size, the page shows no console error and no failed request, and the start
  screen and its picture of the train (`web/train_electroliner.png`, not touched) are as before. Laid over white,
  black, the page's dark colour, mid-grey and a light and a dark tab strip's colours: no halo, nothing of a backdrop,
  no holes.
- **What the small sizes show and do not.** At 32 px the headlight, the window band, the green letterboard, the striped
  belt (as one tan) and the orange skirt each read; at 16 px they are a few pixels apiece and the stripes cannot be
  told from one another: that is the livery at that size, not a fault of the scaling. The name on the side is legible
  from 192 px only.
- **Not done:** no separate 16 px file (Chromium's own reduction of the 32 px one was compared with one made here and
  is as good; on a screen of two device pixels to the pixel the 32 px file is used as it is), no `favicon.ico` (every
  browser that reads the link lines takes the PNG), and no web-app manifest. The renderer's new option is for tools
  only: in the page `Sim::alone` stays 0 and nothing is drawn differently.

## The ends of the 'L''s platforms: closed and railed, and an audit of every one (0.2.64)

**What was wrong.** The owner's note: "end cap of many station platforms on L like wellington not drawn". The
model draws a high platform in five places, and they ended differently:

| the platform | drawn by | its end, before |
|---|---|---|
| a side platform of the 'L' (the Loop's, the two-track stations to Chicago Avenue, the local stations of the four-track line where no two tracks stand far enough apart for an island: Sedgwick, Armitage, Diversey, Wellington; the Evanston line's Main, Dempster, Davis, Isabella) | `sidePlatform`, `src/sim.cpp` | **open**: a deck and two side faces, nothing across the end, so that one saw into the platform; no railing across |
| an island platform of the 'L' | `islands`, `src/sim.cpp` | one plain face; no railing across |
| the North Shore's side platform at Foster, Noyes and Central (Evanston line) | `nsl_platform`, `src/ev_stations.cpp` | **open**, as the side platforms |
| a platform of another elevated line, or of the South Side 'L' south of Roosevelt Road | `build_old_platforms`, `src/world.cpp` | a bare deck on posts, its end closed by the deck's own thickness; railings along the sides only |
| a timber platform beside the track north of Howard (the closed local stations, a wayside platform on a high bank) | `platform_fitted`, `src/sim.cpp` | closed and railed across already; not touched |

Wellington is of the first kind (its four tracks stand 3.6 m apart, so it has a side platform outside each outer
track, as it had), and so are all eighteen stations where the fault showed on the main line.

**The audit** (`PLATENDS=1 ./build/shot <dir> zzzz`, and with `LINE=1`; `PLATENDS=2` lists only the faulty ends).
Each builder notes the two ends of every platform it draws; `plat_ends_probe` (`src/world.cpp`) then looks in the
mesh as built, not in the code that built it: at three places across the end, 0.10 m under the deck's top, for a
face square to the platform within 0.35 m of the end (the deck's end); the same half way down what stands under
the deck (the framing's end); and at 0.35 and 0.65 of the way across for a bar between 0.3 and 1.2 m over the deck
(a railing across). It also measures the nearest track's centre line (the route's own tracks, the southbound Loop
line, every side track as drawn) to the deck's end and to the railing. Run on the meshes before anything was
changed, and after:

| | ends | deck's end open | framing's end open | no railing across |
|---|---|---|---|---|
| main line, before | 170 (40 island, 72 side, 58 other lines') | 72 | 72 | 170 |
| main line, after | 170 | 0 | 0 | 1 |
| Evanston line, before | 202 (50 island, 88 side, 6 North Shore, 58 other lines') | 94 | 94 | 202 |
| Evanston line, after | 202 | 0 | 0 | 1 |

The Evanston line's 202 are every such end there is (it shares the track to Howard); the 33 timber ends beside the
track north of Howard on the main line were closed and railed before and are still. The one end without a railing
is the east end of Indiana Avenue's outer platform (the one beyond the pocket track, on the north side of the
structure), where a track of the model runs through the platform (below).

**What an end is now** (`plat_end`, `src/world.cpp`, called by all four builders):

- the deck's end: an edge board 0.24 m deep under the last plank, lighter than what is under it;
- the end of the framing: a face from the edge board down to where the platform's sides reach (0.5 m under the
  rail on the 'L'; at the North Shore's side platforms 0.6 m under the deck by the track and 1.6 m at the back, as
  their two sides are); the platforms of the other lines, which are a deck on pairs of posts, have instead a cap
  across each pair of posts under the deck, so that the end pair with its cap closes the end;
- a railing across: a top rail 1.0 m over the deck and a middle rail on square posts, in the dark green of the
  platform's own railing. On a side platform it runs from 0.3 m in from the track's edge to the railing along the
  back; on an island from 0.3 m in from each edge.

From photographs on chicago-l.org: Sheridan's wooden platforms seen from the curve, 3 September 2001
(`stations/images/Howard/sheridan07.jpg`): the platforms end square, the edge board over the last bent, which is
boarded across as the sides are; Fullerton's northbound platform, 6 August 1957
(`stations/images/Howard/fullerton004.jpg`) and 30 July 1969 (`fullerton009.jpg`): the deck on plate-girder
stringers under its edges, and at the far end a board railing right across the platform; Wellington, 20 August
1970 (`trains/gallery/images/4000/cta4264.jpg`), 4 October 1972 (`trains/gallery/images/6000/cta6301.jpg`) and 2
September 2002 (`stations/images/Ravenswood/wellington06.jpg`): the original platform on a steel girder with pipe
railings and grille panels along its back, and the later wooden extensions with a plain railing of boards. The
station's page says the same: "tubular railings and posts with panels of decorative, ogee patterned metalwork";
"the platform extensions had plain wooden railings". ESTIMATED: the edge board's depth, the rails' heights, the
posts (0.10 m square). ASSUMED: that the railing was dark like the model's others (Fullerton's in 1957 was white
boards); that it ran right across every end (some ends had a gate and steps down to the walk for trainmen: not
drawn).

**Where an end meets something.** No platform end of the 'L' in the model meets a station house, a stair or a
bridge: the stand-in houses and their stairs stand behind the middle of a side platform, the islands' stair
enclosures in their middle or (the Evanston line's modelled stations) well inside them, the steel stairs at Main,
Dempster and Davis come up along the back, and Linden's house stands at its own place 70 m west of the model's
track. So every end has the railing. On the other lines' platforms the stair to the street leaves the back 3 m
from an end: the railing across the end stays, and the railing along the back, which ran on across the stair's
head, is now open there (2 m, a post each side).

**Clear of the tracks.** The railing keeps 1.7 m from the centre line of every track whose rails lie from 3.0 m
under the platform's own to 2.3 m over them; where a track passes nearer it stops short, and there is none where
less than 0.9 m would be left. After: the nearest any railing stands to a track is 1.75 m. The check found
platforms that themselves stood in a track's way at their ends, which the railing would have made plainer:

- two island platforms, put right in the drawing: an island is laid in the gap between two of the route's tracks
  for up to 105 m either way, and at Berwyn a crossover (a side track) passed 1.04 m from the corner of its south
  end, at Howard on the main line the lead across the north end of the west island passed through its tip (0.13
  m). Each end is now drawn back 5 m at a time until every side track's centre line is 1.45 m clear of it: Berwyn's
  south end 10 m, Howard's 15 m. No other island moved; the Evanston line's islands are where they were.
- nine ends of the other lines' platforms, **left as they are**: 35th Street's west platform (both ends: the
  southbound track's centre line 0.77 m from its south end and 1.37 m from its north end; the platform is straight
  and the track curves, and it is within 1.5 m of the track for about 45 m in from each end); Indiana Avenue's
  outer platform beyond the pocket track (a side track 0.54 m from its east end, and within 1.5 m of the platform
  for 48 m in from there); the Metropolitan's
  Franklin and Van Buren (two ends, 0.84 and 0.74 m) and Canal (the four ends of its two islands, about 0.5 m:
  the tracks close in before the islands end). These are placed by `tools/old_l.py` (straight platforms of ASSUMED
  length) and want their data made again, not a change to the drawing; a train on those tracks passes through the
  platform's corner as before. Their end railings stop 1.75 m or more from the track.

**Also put right in passing** (the other lines' platforms): the underside of the stair to the street and of the
canopy lay in one plane with the top and showed through it as a speckle; each is now a little under it.

**Triangles.** The stations' mesh: about 153,600 before, 156,310 after on the main line (about 116,300 and
119,834 on the Evanston line); the other lines' platforms, every section's together: about 23,000 before, 26,372
after (the audit prints both).

**Left out:** the framing itself (joists, stringers, the bents and their bracing): the sides of the 'L''s
platforms are still plain faces, and the end is a face of two tones; the original stations' pipe railings with
grille panels; gates and steps at the ends; the names and lamps at the ends.

## What is drawn by its distance from the eye; the free camera's buildings away from the line (0.2.64)

The owner asked (22 December 2026) for the viewing distance of gravestones, building interiors and the like to be worked
out from the camera, not from the tracks, if that can be done without cost to the frame rate. Two different things decide
what the free camera sees away from the line, and they have different answers.

**What the scene does not hold** (`tools/build_scene.py`: nothing is there to draw; a change means a bigger scene and a
scene build). Each is taken to a distance from the track:

- grave markers, within 380 m (and more than 12 m); a cemetery's outline, its wall, drives and trees go on to 900 to
  1100 m, so the markers end in a line across a large cemetery. On the Evanston line Calvary runs 880 m back from the 'L'
  and has markers on 41 per cent of its ground (3,568); from the main line, which passes 164 m from its corner, on 17 per
  cent (1,384). Graceland has them on 61 per cent, St. Boniface on 19;
- buildings, 520 m in the city south of Howard Street (1000 m where the 'L' turns at Sedgwick and North Avenue, any
  distance along Lake Street west of Tower 18 and along the Metropolitan main line), 840 m north of Howard, 650 m along
  the Evanston line's own part, 1500 m on the side of a large cemetery or park; streets, their lamps, signals and stop
  signs, and the drives of cemeteries and parks, 1000 m; parked cars stand in lots beside the larger buildings, so
  wherever those are; moving traffic only on through streets that come within 650 m of the track;
- trees beside streets and houses, 430 m (960 m at the Sedgwick and North Avenue turns); a cemetery's or a park's own,
  900 m; Grant Park's groves, 1500 m;
- rivers and ponds, 1500 m; the high-tension lines, 6000 m; the ground itself (`tools/build_route.py`), 1200 m from the
  track and 3000 m to the east for the lake shore: beyond it the free camera is over the flat far land.

None of this was changed. What whole cemeteries would cost was worked out by running the builder's own rule over the
scene as generated, with a stream of random numbers of its own so that nothing else placed by chance would move: 31,699
more markers on the main line (20,929 now) and 5,243 more on the Evanston line's own part (Calvary 3,568 to 8,638), about
12 triangles each: 378,000 triangles along the whole main line, 0.4 MB more scene data, 45,000 more triangles in the
frame beside Graceland (0.9 per cent there), 60,000 beside Calvary on the Evanston line and 87,000 from the main line.
Trees out to the buildings' reach would be about 57,000 more (62,000 stand within 430 m now; 50,700 buildings stand
beyond it), 60 triangles each in leaf: by that count some 4 per cent more triangles in a frame in the city and up to 9
north of Howard (an estimate, not measured).

**What the simulator holds and chooses to draw or to build.** Already by the eye before this: the landmarks (their
distant form beyond 4500 m of the eye, their near form within; a station's or a church's rooms through its windows
within 1000 m; the Evanston line's station houses within 1200 m), Tower 18 and the lattice of towers and catenary
bridges (1665 m), road vehicles (1600 m, their lamps 700 m), the CTA's and the branch lines' trains (3500 m, glass and
poles 1200 m), the name boards, the stop areas and the sounds. Everything a section holds (ground, track, streets,
buildings, trees, grave markers, parked cars, fences, a campus's or a cemetery's grounds) is in the section's one mesh
and is drawn whenever the section is loaded; sections are loaded 4500 m ahead and 2000 m behind along the line, counted
from the train's front or from the point of the line nearest the free camera, and the tiles of ground beyond the strip
within 7000 m of that point and 1250 m of the track. That was left as it is: it already follows the camera along the
line, and a section takes 20 to 100 ms to build.

Changed:

- **Drawn by the distance from the eye**, at the distances they had along the line from the train's front (or from the
  free camera's place on the line): the crossings' gates and wigwags (2500 m), the block and siding signals (2500 m), the
  speed boards (1500 m), the street signals' lamps (sections within 1500 m, lamps within 380 m), the other North Shore
  trains (3500 m; their poles 1500 m, their glass 1200 m, their lamps 2500 m). `sim_draw`, src/sim.cpp. From a train
  nothing differs but where the line bends: beside Graceland a two-car train 3,680 m off along the line and 3,495 m off
  by eye is now drawn.
- **Lamplight** (the pools on the ground and the lamps' halos of a section, `Section::lights`) fades out by 380 m from
  the eye in both backends, but was drawn for every section within 2600 m along the line: after dark up to half a million
  triangles a frame that could not show. A section's is now drawn while any of the box that holds it (lying along the
  track; `world_lamplight_from`) is within 380 m of the eye. The pictures are the same pixel for pixel.
- **The free camera's buildings.** A building's windows, doors, chimney and shops are modelled where a train passes it
  closely: within 230 m of the track or 150 m of the southbound line round the Loop (`building_near_track`,
  src/buildings.cpp). Elsewhere it has plain walls with a lamp or two for the night, and bare panes on the walls turned
  to the track; 72 per cent of the scene's 108,000 buildings are so. Modelling them all in full would add 17 to 34 per
  cent to a frame's triangles in the city and 40 to 80 MB of mesh (measured), so the rule stays for a train. With the free camera out the world
  is built for an eye that roams (`World::roam`, `world_roam`): in each section those buildings go into a mesh of their
  own (`Section::wide`), in bands 200 m deep outwards from the line on each side (`WideBand`). While the eye is within
  200 m of a band's box the band is built again in full (`world_eye`, one a frame; 2 to 12 ms each on this machine,
  against 20 to 100 ms for a section) and drawn in place of its run of the plain mesh; it is let go when the eye is
  300 m away. 200 m, not 230: an eye over the track itself, where a train's would be, asks for nothing. Entering or
  leaving the free camera builds the sections about it afresh, as starting a run does.

**Measured** (`VIEWCOST`, tools/shot.cpp: what a frame hands the graphics card, nothing being culled before it; the
free camera 200 m to the side of the track, 40 m up; 10 a.m. and 10 p.m., 6 June). Triangles a frame, before and after:

| place | cab, day | cab, night | free camera, day | free camera, night |
|---|---|---|---|---|
| the Loop, Lake Street (6.2 mi) | 8,403,017 = 8,403,017 | 8,926,785 to 8,731,353 | 8,441,649 to 8,513,363 | 8,968,995 to 8,775,953 |
| Graceland Cemetery (12.2 mi) | 4,852,507 to 4,864,715 | 5,194,843 to 5,020,183 | 4,892,397 to 4,904,605 | 5,234,625 to 5,059,965 |
| Loyola (15.2 mi) | 4,090,756 = 4,090,756 | 4,311,430 to 4,173,658 | 4,101,620 to 4,120,780 | 4,347,406 to 4,237,338 |
| open country (31.1 mi) | 1,083,533 = 1,083,533 | 1,280,397 to 1,236,933 | 1,138,921 = 1,138,921 | 1,335,853 to 1,292,233 |
| Milwaukee (92.6 mi) | 3,363,166 = 3,363,166 | 3,653,612 to 3,465,764 | 3,524,542 to 3,551,788 | 3,831,078 to 3,654,564 |

Draws: the cab's by day are the same but beside Graceland (833 to 837, the train named above); at night 13 to 17 fewer;
the free camera makes 23 to 40 more (one for each section that has such buildings, and one for each band in full). The
mesh held is the same from the cab, and 1 to 4 MB more with the free camera at these places (20 MB flying low through
the Loop). Calvary
on the Evanston line: cab by day 4,147,761 both, at night 4,386,203 to 4,200,419. Twenty pictures from these places,
before and after the first two changes, are the same in every pixel; with the third, the cab's are still the same and
the free camera's differ only where a band is in full. Flown 3 km at 25 to 60 m/s (`FLYCOST`): 11 to 33 bands built on
the way, the longest 12 ms, every mesh accounted for at every frame.

**Left as it is**, each for the owner's decision:

- the markers and the trees above (the scene);
- the stations of the whole line are one mesh (149,000 triangles on the main line) and their lamplight another
  (158,000), drawn in every frame wherever the eye is: 2 per cent of a frame in the Loop, 14 per cent in open country by
  day and 24 at night. Cut into parts by place and drawn by the eye they would cost a handful of draws instead;
- lamplight in the Loop is still drawn for most sections (a section's lies up to 1000 m either side of a line that
  turns three corners there, so its box reaches the eye): cut into bands as the buildings are it would save about
  another 300,000 triangles a frame there at night;
- 213 of the 924 high-tension towers stand more than 1500 m from the track and have their bracing in two panels, not
  five, however near the eye comes (`build_towers`); and the lattice's near form goes by the eye's distance from the
  section's middle on the track, so a tower far out never shows it to an eye beside it;
- the ground beyond 1250 m of the track, and the sections along the line, as above.

`tools/shot.cpp` has three new modes: `VIEWCOST` (the figures above; `VIEWCOST_PARTS` says where the triangles are and
how long the sections take to build), `SPOTF` (views from the free camera itself; `SPOTF_PLAIN` without the buildings
in full) and `FLYCOST` (the free camera flown along a line). The software backend counts the draws, triangles and
vertices it is handed and the bytes of mesh held (src/gfx_soft.h). Not run here: the tests and the web build.

## Every cemetery filled with grave markers (0.2.64)

The scene held grave markers only within 380 m of the track, so a large cemetery's stones stopped in a line across it:
Calvary, which runs 880 m back from the 'L', had them over 41 % of its ground from the Evanston line and 17 % from the
main line. `tools/build_scene.py` now makes a second pass over each cemetery for the ground beyond 380 m, by the same
rule (the same rows, spacing, share of lawns left open, kinds and heights), drawn from a stream of random numbers of its
own so that nothing else the scene places by chance moves (the owner's instruction, 22 December 2026, after the
question of drawing near detail by the eye's distance: stones that are not in the scene cannot be shown by any test).
Counted by running the rule over the generated scene before the change: 31,699 more markers on the main line (20,929
before) and 5,243 more on the Evanston line's own part (Calvary 3,568 to 8,638); about 378,000 triangles over the whole
line, under 1 % of a frame beside Graceland and 1 to 2 % beside Calvary. The build prints "grave markers beyond 380 m of
the track". It takes effect at the next making of the scene, on both lines.

## The stations drawn in parts; street and yard trees out to the buildings' reach (0.2.64)

Two of the things left for a decision in "What is drawn by its distance from the eye", above; the owner said yes to both
(22 December 2026).

**The stations.** The platforms, shelters, canopies, lamps and signs of every station of the line are one mesh (156,310
triangles on the main line, with the platforms' ends closed and railed) and their lamplight another (157,842), and both
were drawn in every frame wherever the eye was: a train in open country drew every platform from Roosevelt Road to
Milwaukee. Each mesh is now cut into parts by place as it is built (`mesh_parts`, src/mesh.cpp: runs of its triangles in
the order they were made, none reaching more than 150 m across the ground, so nothing is moved and the whole would be
drawn exactly as before; 187 parts and 107), and a frame draws the parts whose boxes can be in the picture (`draw_parts`
and `in_view`, src/sim.cpp): not wholly behind the eye, off a side of the view, or beyond its far plane. Parts that
follow one another go as one draw. A part of the lamplight must also lie within the 380 m at which lamplight has faded
out. No distance of its own is set on the stations at this setting: lamps and lit windows show a long way after dark (the
haze dims a lamp less than half as fast as a wall), so the far plane, which cut them off before, still decides. The
distances are in one place, src/world.h: `VIEW_FAR` (the far plane, 16,000 m), `STATION_REACH` (three times that, so it
leaves out nothing the far plane does not; brought in, it draws fewer stations), `STATION_PART`, `LAMPLIGHT_REACH`.

Nothing changes in what is seen: 41 pictures before and after are the same in every pixel (the cab and the free camera at
seven places on the main line and two on the Evanston line, by day and at 10 p.m.; the cab's view turned to the side and
back at Howard and wide in the Loop at night; from Roosevelt Road, where the far stations stand at the far plane; 400 m
short of Dempster Street, at the edge of its lamplight). The software renderer does not cut at the far plane as the page
does, so for these comparisons it was told to (`soft_far_clip`; `SOFT_FAR=1` in tools/shot.cpp; off otherwise, and the
Roosevelt Road pictures are the same without it too).

Triangles a frame, before and after (`VIEWCOST`; free camera 200 m off the track, 40 m up; 10 a.m. and 10 p.m.):

| place | cab, day | cab, night | free camera, day | free camera, night |
|---|---|---|---|---|
| the Loop, Lake Street | 8,597,713 to 8,449,883 | 8,912,031 to 8,608,887 | 8,705,983 to 8,558,153 | 8,955,137 to 8,651,993 |
| Graceland Cemetery | 4,912,757 to 4,806,987 | 5,063,967 to 4,800,355 | 4,952,391 to 4,814,483 | 5,103,581 to 4,807,831 |
| Loyola | 4,112,951 to 4,001,891 | 4,193,777 to 3,927,877 | 4,142,071 to 4,034,077 | 4,256,747 to 3,993,913 |
| open country (31.1 mi) | 1,101,301 to 959,573 | 1,253,239 to 953,669 | 1,156,473 to 1,019,597 | 1,308,323 to 1,013,605 |
| Milwaukee (92.6 mi) | 3,447,476 to 3,293,886 | 3,542,164 to 3,230,732 | 3,637,620 to 3,484,030 | 3,732,636 to 3,421,204 |

That is 2 to 5 per cent fewer from the cab by day in the city and 13 in open country; 3 to 9 and 24 at night. The draws
are the same to within one (the Loop 2384 and 2171 at night, open country 516 and 506 to 505), and so is the mesh held
(the parts are 9 KB).

**Trees.** `tools/build_scene.py` set street and yard trees only within 430 m of the track (960 m at the Sedgwick and
North Avenue turns) while buildings are kept to 520 m in the city, 840 m north of Howard and further in places
(`reach_of`): beyond 430 m the houses stood on bare streets. The same candidates (a tree each side every 13 m along the
lesser streets, with gaps; one near every second house or flat) are now kept out to the buildings' reach, by the same
tests (within 42 m of a building, clear of footprints, junctions, the railway and the open land). Their places and
heights were always drawn with the others'; their seeds come from a stream of random numbers of their own, so that
nothing the scene placed before or places after moves. It takes effect at the next making of the scene, on both lines.

Counted by running the rule over the scene as generated (within the old limit that run places 56,633 trees where the
scene has 56,857, so it counts as the builder does; the builder's new lines, run on the same candidates, pick the same
trees): 42,062 more on the main line (11,077 from 430 to 520 m, 23,818 from 520 to 840 m, 7,167 beyond: at the two
turns, in the Lake Street strip and across the large cemeteries and parks) and 4,636 more on the Evanston line's own
part. In leaf a tree is
50 or 70 triangles and about 4 KB of mesh: 2.5 million triangles over the whole main line and 0.5 MB more scene data. In
a frame from the cab: the Loop 848 more trees, 50,000 triangles (0.6 per cent); Graceland 3,167 and 190,000 (4.0);
Loyola 2,602 and 156,000 (3.9); open country at 31 mi 1,208 and 73,000 (7.6); Milwaukee at 92.6 mi 3,090 and 186,000
(5.6). It is more than a tenth in the towns north of Howard, where houses with trees fill the whole 840 m and the frame
is light: about North Chicago and Waukegan (42.5 to 47.6 mi) up to 270,000 on 1,699,000 (16 per cent), Kenosha (57 to
64 mi) 422,000 on 2,116,000 (20), Racine (67 to 72 mi) 342,000 on 2,115,000 (16), Milwaukee's south side (88 to 91 mi)
375,000 to 452,000 on 3,095,000 (12 to 14), Skokie (18 to 19 mi) 180,000 on 2,056,000 (9); on the Evanston line from
Wilmette on (20.5 to 22 mi) about 11. Those frames stay under a third of the Loop's; the mesh held there grows by up to
31 MB (Kenosha 209 MB before). Bare in winter a tree is 86 triangles, so the shares are somewhat higher then.

`TREES_FAR_KEEP` in the builder thins them by distance if that is wanted (the share kept at 430 m and at 840 m, in
proportion between, the second figure beyond). It is (1, 1): the scene keeps all of them, which is what the highest
render quality draws. Thinning belongs to the lower render qualities, when the trees are drawn, and not to the scene
(the owner, 22 December 2026; for an hour that day the builder itself was set to thin them, which would have thinned
them at every quality, and that was undone before any scene was built). The figures to aim at there, counted by running
the builder's own lines over the candidates with other shares (nothing built): (0.9, 0.2), nine in ten at the old limit
so that no edge shows there, falling to one in five at 840 m and beyond, keeps about 22,000 of the 42,062 on the main
line, and the most in any frame is then about 11 per cent (the cab at 60.6 mi, Kenosha) against 20; 19 of the 754 frames
200 m apart along the line gain more than a tenth and none more than 12 per cent. Others: (2/3, 1/3) 20,466; (1, 0.1)
21,720 and 10.6 per cent; (1, 0.2) 23,981 and 11.8; (0.75, 0.25) 20,280 and 10.2. The build prints
"street and yard trees: N within 430 m of the track, M more beyond it out to the buildings' reach": on the main line M
should be about 42,000 and the scene's trees about 116,000 in all (74,051 before); on the Evanston line its own trees
should rise from 10,695 to about 15,300.

`tools/shot.cpp`: `SECTIONTRIS=file` writes every section's triangles (its own mesh, lamplight, lattice near and far), for
working out what a frame holds anywhere along the line without rendering it. Not run here: the tests, the web build and
the scene build.

## The blow on a rail joint: tick, knock, truck and body (0.2.64)

Asked: "give click of hitting rails lower more impactful sound as would be realistic. the trucks and even chassis must
thud a bit." `web/sound.js` only (`jointVoice`, in place of `click`); nothing else in the mix, the master and its
compressor are as they were.

- **What was wrong, measured.** Each knock was two struck FM voices, at 82 Hz and 410 Hz, both over within a fiftieth of
  a second (under a tenth of the peak after 18 to 21 ms): less than two cycles of the low one. Rendered alone and set
  against the running sound of the train in the same band (rumble and motors, in the cab, power on), the knock's part
  below 250 Hz lay 3 to 10 dB under it at 15 and 40 mph and 12 to 18 dB under it at 80 mph (from 0.2.2 the knock fell to
  half between 30 and 72 mph), while its part from 250 to 2000 Hz stood 2 to 16 dB over it at 15 and 40 mph (and 6 dB
  under at 80 mph, where next to nothing of the knock came through at all). So what was heard was the upper part alone:
  a click. From outside the same, 8 to 20 dB under below 250 Hz.
- **What a joint blow is.** A wheel of the Electroliner carries about five tons (214,000 lb on five trucks, ten axles:
  the Illinois Railway Museum's roster page for 801-802 and Wikipedia's article). Dropping across the gap between two
  rails it strikes the end of the next: a force of a few thousandths of a second, with a short sharp part and a slower
  heavy one (the P1 and P2 forces of the track literature, so named by Jenkins and others in 1974, as the papers below
  have it; Jenkins was not read). What is heard is what that sets ringing. The voice makes it so: the blow is a pulse 4
  ms long (1 ms up, 3 ms down; a fifth shorter at 80 mph, a quarter longer for the truck's second axle) fed to a
  bandpass filter for each part, which rings at its own frequency and dies away by its own damping (to a tenth in 0.73 Q
  cycles). The parts, with frequency and Q at a stand and at 80 mph (each is damped more as speed rises, so that blows
  stay apart):
  - *tick*, 1000 Hz, Q 5: steel on steel at the rail ends. Tao and Zhang (Journal of Vibration and Control 29, 2023,
    "Characterization and mitigation of wheel-rail impact at a singular rail defect") find the main energy of such an
    impact at 630 to 1100 Hz, dying away within a few thousandths of a second; Lei, Ge, Li and Thompson (Journal of
    Sound and Vibration, 2022, "Wave interference in railway track due to multiple wheels") put the rail's pinned-pinned
    resonance about 1000 Hz.
  - *ring*, 430 Hz, Q 6: the rail on its seat (a peak "resulting from the resonance of the rail mass on the pad
    stiffness, occurs in the region 300-500 Hz", Lei and others; 260 to 336 Hz in Tao and Zhang). Their track has rubber
    pads and concrete ties; that a rail spiked to wood ties rings in the same region is ASSUMED.
  - *knock*, 135 to 165 Hz, Q 2.4: rail and ties on the ballast. Lei and others: "a ballasted track has a highly damped
    resonance at about 100 Hz related to the total track mass bouncing on the stiffness of the ballast", and another of
    the ties at 200 to 300 Hz; Tao and Zhang's impact has peaks at 100 and 260 Hz. One broad resonance is put between
    them; its exact pitch is ASSUMED.
  - *truck*, 82 to 90 Hz, Q 4.2 to 2.8, and *frame*, 2.07 times that, Q 7 to 5: the truck frame. A modal test of a
    welded steel truck frame of an electric car (Kim and others, Korea Railroad Research Institute, "Natural Frequency
    Evaluation of a Composite Bogie Frame and a Steel Bogie Frame", Korean Society for Precision Engineering autumn
    conference 2012) found its first bending modes at 79.9 Hz (cross beam), 82.3 Hz (side beams, vertical) and 106.0 Hz
    (lateral). The Electroliner's trucks have cast steel frames by the Commonwealth Steel
    Company (the museum's page); that they answer at about the same pitch is ASSUMED, and so is the second part an
    octave up (put there because a small loudspeaker can give it).
  - *body*, 46 to 52 Hz, Q 4.8 to 2.8, 12 ms after the rest: the underframe and floor. The slow part of the blow is the
    wheel and axle bouncing on the track, "the so-called P2 resonance of the wheel mass on the track stiffness" at about
    50 Hz (Lei and others; 45 Hz in Tao and Zhang); the car's own body modes are under 10 Hz (the same paper) and are
    felt, not heard. That the floor booms at the pitch of that bounce, how loud, and the 12 ms, are ASSUMED. (The
    Railway Technical Research Institute of Japan reports that a car's floor panels move more than its sides and that
    what comes up from the trucks is loudest over them: taken from a search summary, not read at the source.)
  - *span* and *span2*, 60 to 76 Hz and twice that, Q 9 to 6, on a steel span or the 'L' structure only: the pitches of
    the span's drumming in `rumbleVoice`, struck. A review of railway bridge noise (Li and others, "Review of recent
    progress in studies on noise emanating from rail transit bridges", Journal of Modern Transportation 24, 2016) has a
    steel bridge's own noise as the main source at 50 to 800 Hz, and for a bridge of steel girders under a concrete deck
    the sound's peak at 40 to 125 Hz, with the girder's web and bottom flange moving most at 63 and 80 Hz.
  - *ground*, 72 Hz, Q 3.8 to 2.8, for other trains only, in place of truck and body: the thud of a passing train's
    trucks as the ground brings it. Its pitch is ASSUMED (between the truck's and the body's).
  The parts' first swings alternate in sign. All one way they piled up into a spike 1 ms after the blow began, which was
  then the loudest instant of it and a click of its own; now the largest swing is the truck's, 5 to 6 ms in.
- **Where the ear is.** Inside the train (cab, coach, lounge) the truck's thud and the body's boom lead and everything
  passes a low-pass at 900 Hz, as through the floor. Outside, tick, ring and knock are stronger, the body's boom a third
  of what it is inside, the low-pass at 3600 Hz; the blow is taken to come from a truck 3 m further along the train than
  the train's nearest part, and nearer than 14 m (the view from before the nose is 6.6 m off) it is held to what it is
  from 17 m (see the peaks below). On a steel span the two span parts are added, about a third and a quarter of the
  truck's level.
- **Other trains** (the North Shore's and the CTA's alike, placed round the camera as before): tick, ring, knock and
  ground, every half rail length as before, two blows a wheelbase apart; tick and ring fall away with distance faster
  than the knock, and the ground's part not at all beyond the train's own fall with distance, so that a train going by
  near at hand is knocks and thuds with a clack on them, and a train far off a soft thudding. Measured alone for a train
  at 25 m/s 20 m off: peak 0.105 before, 0.176 now; in the 60 to 110 Hz band 0.029 before, 0.068 now; 100 to 250 Hz
  0.037 and 0.103; 250 to 600 Hz 0.056 and 0.049; 600 to 2000 Hz 0.012 and 0.011.
- **Speed.** A blow's strength grows from 0.35 at a walk to 1 at 16 mph, as it did, and besides from 0.9 of that at a
  stand to 1.15 at 80 mph, where before it fell to half between 30 and 72 mph so that the knocks should not run
  together; the parts' damping keeps them apart now. At 80 mph the joints come three a second and the truck's two axles
  56 ms apart: a blow is under a tenth of its peak 37 ms after it and under a hundredth after 76 ms (in the cab; 12 and
  42 ms outside), and nothing measurable is left when the next joint comes at any speed tried.
- **Phones.** A phone or tablet (a coarse pointer, as for the choice of panner) is taken to be heard through its own
  small loudspeaker (ASSUMED): the body's boom is 0.3 of its level, the truck's 0.75, the frame's octave 1.5 and the
  knock 1.2. Rendered in the cab at 40 mph, 39 per cent of the blow's energy is then under 100 Hz and 60 per cent from
  100 to 250 Hz (75 and 24 on a computer), and through a 180 Hz high-pass, standing for such a loudspeaker, its peak is
  0.098 where the computer's version gives 0.073.
- **Measured** (rendered offline in Chromium from `web/sound.js` as the game drives it, 60 updates a second, the joints
  alone and then the whole mix; levels at the master, where full scale is 1; ballasted track; before, then now). One
  joint's two blows, in the cab at 15 / 40 / 80 mph: peak 0.084 / 0.084 / 0.046, now 0.161 / 0.203 / 0.222; largest
  swing 3 ms after the blow begins, now 5 to 6 ms; under a tenth of the peak after 18 to 21 ms, now 61 / 49 / 37 ms;
  under a hundredth after 41 to 46 ms, now 130 / 110 / 76 ms; energy below 120 Hz over energy above 1000 Hz 17 dB, now
  45 / 46 / 50 dB (below 120 Hz up 13 to 17 dB, 100 to 250 Hz up 11 to 17 dB, above 600 Hz down 13 / 12 / 6 dB);
  strongest pitches (40 mph) 79 Hz, 286 Hz (-7 dB), 465 Hz (-9 dB), 866 Hz (-20 dB) and 1682 Hz (-22 dB), now 51 Hz and
  88 Hz (-1.4 dB), then 275 Hz (-25 dB) and 423 Hz (-27 dB). Outside at 14 m: peak 0.052 / 0.053 / 0.030, now 0.123 /
  0.160 / 0.168; under a tenth after 16 to 22 ms, now 35 / 13 / 12 ms; under a hundredth after 38 to 42 ms, now 77 / 65
  / 42 ms; below 120 Hz over above 1000 Hz 24 to 25 dB, now 39 to 43 dB (above 600 Hz down 7 / 7 / 0 dB); strongest
  pitches 81 Hz, 286 Hz (-6 dB), 425 Hz (-7 dB), now 90 Hz and 423 Hz (-15 dB). Against the running sound in the same
  band, the blow's part now stands in the cab 7 to 9 dB over it at 30 to 70 Hz, 5 to 9 dB at 60 to 110 Hz, 3 to 5 dB at
  100 to 250 Hz, from 2 dB over to 2 dB under at 250 to 600 Hz and 0 to 8 dB over at 600 to 2000 Hz (where it was 16 / 9
  / -6 dB); outside 0 to 2 dB over at 60 to 110 Hz, 2 to 5 dB at 100 to 250 Hz, within 2 dB of it at 250 to 600 Hz and 0
  to 5 dB over at 600 to 2000 Hz (2 / 4 / -11 dB before).
- **The whole mix: peaks and the compressor.** Power on, the output's peak over a quarter of a minute, cab at 15 / 40 /
  80 mph: 0.23 / 0.39 / 0.55 before, 0.30 / 0.41 / 0.55 now; on a steel span 0.29 / 0.42 / 0.58, now 0.34 / 0.49 / 0.59;
  outside 0.28 / 0.42 / 0.59 before and now. The loudest cases, three minutes each: cab at 80 mph on a steel span with
  horn and bell 0.755 before, 0.832 now; the same on street track 0.877 and 0.879; cab at 40 mph braking on a span with
  horn, a train passing 5 m off whistling and another at 9 m, 0.911 and 0.914; nothing over full scale. The compressor
  does next to nothing at these levels before or now: its gain is +0.74 dB of make-up when the mix is quiet, and in the
  loudest cab case +0.63 dB in the middle and +0.38 dB at the loudest hundredth of the time before, +0.61 and +0.36 dB
  now. No pumping. The mix as a whole is 1 to 6 per cent louder in rms.
- **Found on the way, and not mended (it is the master's, which was not to be touched):** from the camera before the
  train's nose, 6.6 m from it, at 80 mph on a steel span, the running noise alone reaches full scale: over six minutes
  the output peaked at 0.85 to 1.002 before this change, four samples over 1. The blows as first made added to that
  (peaks to 1.045); held as described above they add next to nothing there (0.87 to 1.002 over the same six minutes, the
  same four samples over 1), at the cost of blows 3 dB quieter against the rumble in that one view than in the others. A
  limiter at the output, or less of the train's level so near it, would cure it at the root.
- **Cost.** A blow creates no audio nodes: the resonators stand ready and a blow is three events on one gain, with three
  more at each joint for the joint's own pitch and a few when speed or the ear's place has changed a part (nine a joint
  at a steady speed). `click` made eight nodes a blow: 9 to 48 a second for the driven train at 15 to 80 mph and 67 a
  second for one train passing at 25 m/s (sixteen every half rail); now none, against 20 nodes that stand for the driven
  train (9 filters, 8 gains, a delay, the pulse's source and its gain) and 11 for each other train in earshot, made with
  it and stopped and disconnected with it. The filters are retuned only at a joint's first blow: nothing is left waiting
  on them between the two blows.
- **How it was checked.** Not by ear: by rendering. An offline context driven as the page drives it, the joints alone
  (noise silent, the sustained voices cut off) and the whole mix, at 15, 40 and 80 mph, inside and out, on ballast and
  steel, with the pump, horn and bell, other trains coming and going, the camera going in and out every 2 s, a run from
  a stand to 80 mph and back, a crawl at 1 to 6 mph, and 20 uneven frames a second: no event set in the past, no node
  made for a blow, nothing but numbers in the output. The page itself run in a browser with the new file, through all
  its cameras: no error.
- **Not made, not right, or left as it was.** Nobody has heard it: every level here is set by measurement against the
  rest of the mix, and the first thing to change if it is too much or too little is the blow's strength (`g` where
  `own.joint.hit` is called), which moves all the parts together. Truck wheelbase still ASSUMED 2 m. Still only the
  truck under the listener is made, one beat a joint; the other rail's staggered joints, and switches, frogs and
  crossings (which strike much harder), are not. The other trains' joints do not know when their train is on the 'L'
  structure (the simulator does not say), so only the driven train's blows ring a span. No recording was analysed: the
  figures above are from the literature on modern track and trucks, applied to a train and track of 1941.

## CTA trains and the North Shore's other trains keep clear of one another (not yet published)

The owner: "make CTA trains stop for north shore and vice versa". The two families of computer-run trains knew
nothing of each other (`src/cta.cpp`, `src/nsl.cpp`); each kept clear of its own and of the player's train. A
Metropolitan train had been seen running through a southbound North Shore train at Tower 8.

**How much they overlapped.** Measured with the new run mode (`TRAINS`, below), both families running three hours
with no train of the player's, the centre lines of every CTA car and every North Shore car on the 'L' compared at
every tenth of a second. Tracks side by side are 2.75 m apart at their closest and cars are 2.65 m wide, so
"under 2.7 m" is two cars in one place. Before: 76 times between 6 and 9 a.m. on a weekday on the main line, 96
between 4 and 7 p.m., 10 between 9 p.m. and midnight on a Sunday (83, 90 and 16 on the Evanston line), the nearest
0.00 m each time. After: none, in any of the twelve runs of the table below.

**Where their roads meet.** The North Shore's trains run on the line's own two tracks: northbound on ours,
southbound on the track beside it and, round the Loop, on the line by Wells and Van Buren Streets (the Outer Loop).
- *The same track for miles.* The Ravenswood and the Evanston Express use both: the southbound track from Clark
  junction (the Express from Howard Street, less Armitage to Chicago Avenue, where it is on the middle pair) to
  Tower 18 and round the Outer Loop to Tower 12, and our track from Tower 12 round by Wabash and Lake to Clark
  junction (the Express to Howard Street, less Chicago Avenue to Armitage). On the Evanston line the Express and
  the shuttle share both tracks from Howard Street to Linden as well.
- *Junctions, where a course comes onto one of the two tracks:* Tower 12 (the Outer Loop onto our track, s = 8,745
  to 8,764); the LaSalle Street crossover (the Ravenswood off the Inner Loop, 10,212 to 10,233); the Express off
  the middle pair at Armitage (13,457 to 13,481) and at Chicago Avenue (11,737 to 11,767 southbound); the
  Ravenswood off its branch at Clark junction (southbound, 17,713 on); the Evanston trains onto the southbound
  track at Howard Street on the main line (26,903 to 26,927); the shuttle over its crossover north of Howard Street
  on the Evanston line (27,191 to 27,206).
- *Crossings:* Lake Street's trains across the southbound line at Tower 18, in and out (10,278 to 10,286 and
  10,308); the Metropolitan's across it at Tower 8, in and out (9,314 to 9,324 and 9,344 to 9,348); the Ravenswood
  northbound across the southbound track at Clark junction (to 17,772); and on the main line the Evanston trains
  across our northbound track where it leaves for the Skokie Valley, north of Howard Street (26,962 to 26,984).
- *Against the traffic:* the Evanston shuttle changes ends on the southbound track at Howard Street and runs back
  north on it to its crossover, 285 m on the Evanston line, against any North Shore train coming down from Linden.
- The North-South trains (the middle pair) and the South Side courses nowhere touch the two tracks north of
  Roosevelt Road, and take no part.

**How each knows where the other is.** Which points of each course lie on the two tracks is measured on the ground
when a run begins, for the line in use (`nsl_marks`): on a track within 1.6 m of its centre line and at its
height; in its way within 2.6 m beside such a stretch (a car's corner fouls a car on the track). From that: each
course's crossings, with a waiting place for each; and on each track the places where courses come onto it or cross
it. The courses' own marks (made by `tools/build_cta_paths.py`, which the player's train is still kept clear by)
were not used: they are made for the Evanston line, so that on the main line the Evanston trains' crossing of our
track north of Howard Street is unmarked, and their place where the shuttle turns is 30 m out; and a crossing at a
wide angle is marked only when one of the course's points, 3 m apart, falls within 0.7 m of the track.
`TRACKMEET=2 build/shot` lists what is measured.
- The CTA's trains are told, each step, of every North Shore train that is on the tracks their courses use
  (`cta_route_trains`, from `src/sim.cpp`): which way it runs, its front, length, the speed it is making and how far
  off its next station stop is. Sixteen at most; twelve were out at once in the runs.
- A North Shore train asks, each step, how far it may run (`cta_ahead`, through `Nsl.room`), and comes down to a
  stand there at 0.9 m/s2 as it would for a signal. Its timetable's clock runs slow for it by as much as it is held
  back; it goes on late by that and comes back up to its timetable's speed at 0.7 m/s2. It does not make the time up.

**The rules** (in the words of a tower: who has the road).
1. *Following.* Either stops 30 m behind the other's last car on its track.
2. *A junction or crossing: first come, first over.* A CTA train within 230 m of the place, on its way and with no
   one to wait for, has the road and says so; a North Shore train stops 35 m short of the whole crossing, or of the
   place where the CTA train's corner first comes into its way. A North Shore train that will be at the place within
   three quarters of a minute at the speed it is making (standing: is within 350 m of it) before the CTA train has
   sighted the junction, or while the CTA train stands at a platform or is held by one of its own, has the road, and
   the CTA train waits till its last car is 15 m past. These are the distances the CTA's trains already kept for
   the player's train.
3. *Where the CTA train waits:* at a crossing, at a place found for it where the train stands on one track and
   across no switch or crossing of the line's tracks (Clark junction: on our own track 12 m short of the points, not
   among the North-South tracks); at a junction, 12 m short of the switch that takes it off its own track, or 35 m
   short of the other's rails.
4. *No wait for a train that is not coming:* one with a station to call at first (the Outer track's trains call at
   Quincy and Wells 170 m before Tower 8, and the Metropolitan's cross meanwhile), or with another CTA train
   standing between it and the junction.
5. *A wait ends:* after half a minute if the North Shore train is standing; after 40 s if it can still stop short
   at its ordinary braking. A CTA train that can no longer stop clear goes through, and the other stops.
6. *No one stands on a junction.* A CTA train starts over a crossing of one of the two tracks only if nothing would
   stop it before its last car is clear (as the Ravenswood already did at its own two crossovers). A North Shore
   train that must stop does not stop across a place where a course joins or crosses its track: it stops 35 m short
   of it, if it still can.
7. *Against the traffic.* While the shuttle is on the southbound track between its crossover and Howard Street, or
   within 450 m of turning there, a southbound North Shore train behind it or coming toward it stops 40 m short of
   the crossover. One ahead of the shuttle goes on to Howard Street, and the shuttle follows it in.
8. *The local keeps out of the express's way,* as for the player: a CTA train ahead of a North Shore train on its
   track and within 450 m of it makes no calls and keeps ahead till it turns off; and so does a CTA train in front of
   that one within 250 m, or the North Shore train sits behind a line of them (No. 523 lost three minutes behind a
   Ravenswood train and an Evanston Express held behind a Ravenswood local, before this).
9. *Coming out.* A CTA train does not start onto rails a North Shore train is on or will reach before it could
   stop. A North Shore train whose run begins where the CTA's trains share its track comes out when no CTA car is
   there, close ahead, or behind and too near to stop, and late by as long as that takes. As a run begins, CTA
   trains left by the filling of their lines on a North Shore train's track where it stands, within 60 m ahead of
   it or too close behind to stop are taken off.
The player's train is treated by both families as before: nothing in their dealings with it is changed.
ASSUMED, all of it: no rule of Tower 18, 12 or 8 or of Clark junction for the order of trains was looked for.

**Changed besides.**
- A run that begins or ends at Howard Street (the Shore Line's trains on the main line, the Skokie Valley's on
  the Evanston line) stands there 20 s before its time and 20 s after, not 100 s and 45 s: every CTA train on that
  track now waits behind it.
- `tools/shot.cpp`, `TRAINS=from,to[,v]`: both families run without drawing between two hours (`SPOTS_DOY=155` a
  Sunday, `LINE=1` the Evanston line, `BLIND=1` neither seeing the other, as before). It prints the nearest any CTA
  car came to any North Shore car and each time under 2.7 m, the holds on each side and the longest, any train
  standing over four minutes, North Shore trains brought up short, and how late the North Shore's trains ran. With
  v the player's train goes back and forth through the Loop all the while, braking for whatever is ahead on its own
  track. `TRAINS_LOGS=s0,s1[,from,to]` lists the trains about a stretch every 5 s; `TRAINS_SHOTS` takes pictures on
  the way.

**Measured** (weekday: Tuesday 6 June 1950; Sunday: 4 June, the Ravenswood round the Inner Loop). Nearest: the
nearest a CTA car and a North Shore car came, with the times under 2.7 m. Held: times a train came to a stand for
one of the other family, and the longest. Late: how late the North Shore's trains were on the 'L', all of it from
this (they ran to the second before): the mean, and the latest train.

| line, hours, player's train | before: nearest | after: nearest | CTA held | longest CTA stand, any cause | North Shore held | North Shore trains, late |
|---|---|---|---|---|---|---|
| main, weekday 6-9, none | 0.00 m, 76 times | 2.76 m, none | 44, 35 s | 84 s (before 23 s) | 1, 25 s | 27: 4 s, 43 s |
| main, weekday 16-19, none | 0.00 m, 96 times | 2.81 m, none | 68, 44 s | 75 s (27 s) | 1, 2 s | 31: 3 s, 43 s |
| main, Sunday 21-24, none | 0.00 m, 10 times | 3.09 m, none | 15, 33 s | 55 s (33 s) | 0 | 16: 1 s, 6 s |
| main, weekday 6-9, driving | | 2.76 m, none | 40, 35 s | 86 s | 1, 23 s | 27: 2 s, 19 s |
| main, weekday 16-19, driving | | 2.81 m, none | 65, 51 s | 75 s | 10, 54 s | 31: 2 s, 43 s |
| main, Sunday 21-24, driving | | 3.07 m, none | 20, 33 s | 45 s | 0 | 16: 0 s, 0 s |
| Evanston, weekday 6-9, none | 0.00 m, 83 times | 2.75 m, none | 59, 37 s | 76 s (54 s) | 1, 22 s | 27: 4 s, 43 s |
| Evanston, weekday 16-19, none | 0.00 m, 90 times | 3.03 m, none | 62, 47 s | 75 s (54 s) | 1, 0 s | 31: 4 s, 53 s |
| Evanston, Sunday 21-24, none | 0.00 m, 16 times | 3.09 m, none | 16, 33 s | 55 s (33 s) | 3, 8 s | 16: 5 s, 31 s |
| Evanston, weekday 6-9, driving | | 2.75 m, none | 43, 37 s | 76 s | 1, 6 s | 27: 2 s, 11 s |
| Evanston, weekday 16-19, driving | | 3.03 m, none | 78, 51 s | 75 s | 17, 53 s | 31: 3 s, 53 s |
| Evanston, Sunday 21-24, driving | | 3.07 m, none | 17, 33 s | 53 s | 2, 8 s | 16: 3 s, 31 s |

No train of either family stood four minutes in any run, none was still standing at the end, and no North Shore
train was brought up short (its speed taken off at over 2.5 m/s2). The longest stands of a CTA train for any cause
(75 to 86 s) are new: a Metropolitan, Lake Street or Ravenswood train at its waiting place until it can run clear of
its crossing (rule 6), most often a Metropolitan train on the way in at Tower 8 while trains ahead of it call at
LaSalle and Van Buren. With the player's train driving, the North Shore trains it is gaining on leave their
timetable and run ahead of it to the end of their run, as before; running so they come up behind the CTA's trains
more often (the 10 and 17 holds of the two afternoons, the longest 54 s short of Howard Street, are of this kind
as far as was looked).

**Found on the way.**
- *Midnight.* A start time set for after midnight while the clock was still before it was taken as due at once: in
  the last interval before midnight the North-South line started a train at every step, one on another at the
  subway's mouth and at Howard Street, until all 72 trains were out (59 North-South trains standing at midnight
  where there are 7 at 11:50 p.m.). Corrected (`cta_step`); 24 trains are out at 12:12 a.m.
- *Howard Street on the Evanston line.* That line's own data begins at Howard Street's platforms and has the middle
  pair for its first 100 m only, so the last car of an eight-car North-South train standing there, 20 m beyond, was
  drawn across on the southbound track, through the trains on it. North-South trains are placed by the main line's
  data whatever line is driven (`train_at`).
- NOT CHANGED: for the player's train the Evanston trains' crossing of our track north of Howard Street on the main
  line is still unmarked (the courses' own marks), so a CTA train does not wait there for the player.
- NOT CHANGED: the North Shore's trains do not see one another. No. 200 and No. 700 are in the timetable at the same
  times and run as one train on top of another; on the Evanston line a Skokie Valley train that begins at Howard
  Street comes out on the platform track a Shore Line train may be standing at.
- NOT CHANGED: a North-South train stops for a Ravenswood train crossing ahead at Clark junction but not for another
  North-South train: when the junction is shut for long they stand one on another north of it.

**Not done, or not known.**
- The chance of a stand-off is not ruled out by proof, only not seen in 36 hours of running. Each wait of a CTA
  train on a North Shore train ends of itself (rule 5), and neither family stops on the other's junctions (rule 6);
  what remains without a time limit is a CTA train behind the player's train on its rails, as before.
- North Shore trains at the 'L''s own speed limits: they run to their timetable's speeds, as before.
- Which tracks the North Shore's trains really shared with which CTA trains north of Chicago Avenue in 1950 is as
  the courses were laid (ASSUMED there, 0.1.84 and 0.1.85): nothing in it was looked into again.

**Checks.** No tests were run (they wait for the publish). The twelve runs above and six with `BLIND=1`; four
pictures from above taken in the morning run. Expected of the tests: the quick checks as before (none steps the two
families together and asserts where a train is); the drives through the Loop and the North Side with other trains
on see the same line and stations, with CTA and North Shore trains in other places than before.

## The phone's start menu: a back button, no full-screen button (not yet published)

Two things the owner asked of the start menu (22 December 2026): "the "trains" column is too narrow for the full screen
button so omit that", and "the start menu page also needs a "back" (arrow I presume) icon button on mobile because the
user has no escape".

- **No full-screen button in the menu, on any layout.** The row under the title held Settings, About and Full screen.
  On a desktop and a tablet the trains' column is 250 px wide with 210 px for the row, and the three buttons with their
  words wanted 292 px: "Full screen" broke into two lines (making the whole row 53 px tall instead of 33) and ran out of
  the column under the timetable panel, which hid all but the left half of its icon. On a phone the three were icons and
  fitted (53 px each in the 196 px column), and an iPhone never showed the third (Safari there has no full screen for a
  page). The button is now not shown anywhere (`#fullbtn { display: none }` in `web/index.html`; the element and its
  listener are left in the page). Full screen is still had by F, with the menu open too, by the F in the help line, and by
  the pad's button on a phone or tablet whose browser allows it. Settings and About now share the row at 101 px each on a
  desktop or tablet, on one line.
- **A back button where there are no keys.** On a desktop Escape opens the menu during a run and Escape leaves it again
  for the same run. A phone or tablet opens it by the pad's Menu button (which sends Escape), but with the menu up the pad
  is put away, so there was no way out of the menu except to start another run. The menu now has a button with a
  left-pointing arrow, `#backbtn`, first in that row. It does what Escape does there (`openMenu(false)`): the menu
  closes, the pad comes back and the same run goes on from where it stood (the simulator is given no time while the menu
  is open). It is the same for the free camera, where the button is named "Back to the camera" instead of "Back to the
  run".
  - On a phone it is an icon before the other two (the row is back, Settings, About, 53 px each in the menu's own
    measure): the place nearest the screen's left edge, where a thumb is, and where a back arrow is looked for. On a
    tablet, whose buttons carry their words and whose row has no room for a third, it is a line of its own above the two,
    with its name written out.
  - It is shown only while there is a run to go back to: not before the first run, and not once another route has been
    chosen in the menu (that starts the simulator afresh, and the run is gone; Escape on a desktop does nothing then
    either). It does nothing while the simulator is being started on another route.
  - It is not shown on a desktop (`body:not(.touch)`): the key is there, and the owner asked for it on mobile.

Checked in Chromium driven by Playwright, as an iPhone 13 held sideways and upright and as an iPad, with touches: the
row's buttons lie inside the column, none clipped or overlapping; Settings and About open and close; a run started, power
taken, the menu opened by the pad's button, and the back button tapped: the simulator's clock and the train's place stand
still while the menu is open and go on from the same figures afterwards. The same for the free camera, and after a change
of route the button is gone. On a desktop at 1280 by 800 and in a window 800 wide: two buttons on one line inside the
column, Escape as before, F to full screen and back. Not run: the tests and the web build.

(Changed with the title screen, below: the back button is now on every layout and always there, and with no run it goes
to the title screen.)

## The title screen (not yet published)

What the owner asked for, in the order it came (22 December 2026): "after loading screen, menu screen, "Electroliner" /
"Chicago North Shore & Milkwaukee simulator" / "Start" / "Settings""; then About and Help as well, in the order "start,
settings, help, about"; "can we let the user access settings before and not load anything until after a run is started?
so the flow would be title->start (screen with trains, routes, and map) -> begin (or whatever it is now) then actually
load the scene after everything is seelcted?", and on fetching the simulator ahead of time, "we dont want to load anything
before the user has the opportunity to go into settings and reduce them"; on a phone held upright, "don't force it
portrait i guess. whatever you're doing with the loading screen"; "the title screen should have a mute icon button (like
on the HUD)"; "display version at bottom of title screen".

**What the page does now.** It opens on a title screen, which is part of the page itself and is there from the first
paint. Only the small files are fetched: the page and its scripts, `maps.json` (106 kB), `version.txt`, `timetable.json`
(208 kB), the two maps of the line (11 and 562 kB) and the four pictures of the trains. Nothing of the simulator is
fetched, started or built, and no frame is drawn. Start goes to the chooser (trains, route, timetable, From and To, date
and time, the map), which is filled from the maps and the timetable and needs no simulator either. The chooser's "Start
the run" is where loading begins: the loading screen goes up, `electroliner.wasm` is fetched with its bar, the simulator is
started on the line chosen (`el_line` before `el_init`, so the first line built is the right one and nothing is built
twice), what Settings holds is put to it, the run is set up, and the loading screen goes when the run's first picture is
drawn. Its words are as before: "Downloading the simulator: 5.1 of 11.9 MB", "Starting the simulator…", "Building the
landmarks and the line…", "Drawing the first view…" ("Loading the maps and the timetable…" is gone: they are there before
the title screen's buttons are). Later runs in the same visit find the simulator there and load nothing; a change of line
in the chooser starts it afresh from the bytes kept, at once, as before (`restartOn`), and before the simulator has been
fetched only notes the line. The menu opened during a run is the chooser over the live scene, as before.

**The title screen** (`#title` in `web/index.html`, inside the stage, under the dialogs): the name "Electroliner", the
line "Chicago North Shore & Milwaukee simulator" (it may break once, after the ampersand, on a narrow screen), Start
(`#titlestart`, the one prominent button), and Settings, Help and About as equals in a row under it (`#titleset`,
`#titlehelp`, `#titleabout`); the sound switch in the upper right corner (`#titlemute`); "version 0.2.64" small and dim at
the foot, centred (`#titlever`, from `version.txt` as the chooser's line is, so `make bump` needs nothing new). Over them
the page's own picture of the Electroliner (`train_electroliner.png`, asked for by version as the chooser asks for it),
framed as the chooser frames its trains and no wider than it is drawn (416 px); where the screen is short (a phone held
sideways) the picture stands beside the words. The ground is the page's dark colour. No new image files, no fonts. The
buttons are dim for the fraction of a second until the maps and the timetable are in.
- On a phone held upright it stands upright, as the loading screen does: no orientation of its own was written for it.
  The stage (which is turned on its side for the chooser and the run) is simply not turned while the title screen is up,
  so that Settings, Help and About opened from it are upright too. Start turns the stage, as it has been for the chooser.
  The loading screen is outside the stage and is never turned, as before.
- Keys: Enter or Space is Start (unless a button has the focus, which then takes the key); O is Settings and I is About,
  as everywhere; Q is the sound; Escape does nothing. The focus is put on Start (not on a phone or tablet).
- The chooser keeps its own Settings and About. Its back button is now always there, on every layout, and named by where
  it goes: "Back to the run" or "Back to the camera" while there is one (the same run goes on), "Back to the title
  screen" when there is none (before the first run, and after a change of line). Escape in the chooser does the same; it
  used to do nothing with no run. On a desktop and a tablet the button is a line of its own above Settings and About; on a
  phone the icon before them.

**Settings with no simulator.** Settings could always be changed and were remembered in the browser; what was missing
was that two of them call the simulator (`el_hide_sources` for the buildings left out, `el_placards` for the name
boards). They now go through `toSim(name, value)` in `web/electroliner.js`, which keeps the value under the function's
name and calls the simulator only if it is there; `settingsToSim` puts everything kept to each simulator as it is
started (in `restartOn`: the first one, and each fresh one for the other line; `afterRestart` no longer repeats them). A
setting added later needs only to go through `toSim`. A third argument marks a setter that the simulator takes before
`el_init`: those are called before it, so that the world is built once, as set (none of the present two is: both write
into the state that `el_init` allocates, so they are called just after it, and a stored choice of buildings left out
makes the world load its sections again, once, as it did before; the Render quality setting being added elsewhere is
meant to be one). The stop areas are not a setting of this kind: the frame loop sends them with the run's stops, as before.

**If the simulator cannot be had** (the fetch fails, the server answers with an error, or the program does not start),
the loading screen says so ("The simulator could not be loaded: HTTP 503.") and shows a button, "Back to the menu",
which has the focus: the chooser is as it was left and Start tries again with a fresh fetch. Before, the page was replaced
by the message, which was right when it happened on opening the page. Failures on opening (no WebGL 2, `maps.json` not
to be had) still replace the page.

**Help** (`#helpdlg`, a dialog like About: its close button, Escape, a click outside). On a computer it shows the keys of
a run, copied when first asked for from the help that lies over a run (`#help` in `web/index.html`, its lines for a train
and for the free camera under a heading each), so that there is one text; the copies are not buttons and send no keys. On
a phone or tablet, where that help is not shown and a pad of icons stands in for the keys, it shows the pad's own buttons
with their names (taken from the pad's markup: the icon and its `aria-label`), for a train and for the free camera, and
one line of its own: "A finger drawn across the picture turns the view; two taps look ahead again." No key opens Help:
none shows the help in a run either (H is the horn).

**The sound switch.** The page has one, kept and remembered by `web/sound.js` (`ElSound.toggle`, `ElSound.isOn`, the
browser's `el-sound`); it needs no simulator and no sound begun, so nothing had to be moved. `toggleSound` in
`web/electroliner.js` is now the one way it is changed: Q in a run (Z with the free camera), Q on the title screen and in
the chooser, the pad's Sound button, and the two new buttons, `#titlemute` and, beside the name in the chooser,
`#menumute`. They are the pad's button over again (its speaker, lit while the sound is on; `aria-pressed` says the same),
and every one of them shows a change made by any other.

**The title screen's music** is not in this change; one function, `titleTune` in `web/electroliner.js` (set at the foot
of the file), holds everything asked of it, and does nothing unless the page has `window.titleMusic`. It is called on the
first key, click or lifted finger (but not one on a sound button), whenever the sound switch changes, when the title
screen is shown or left, when a run is begun (`titleTune(1.5)`) and when a failed load is left. It starts the music while
the title screen or the chooser is up with no run in progress and none loading, the sound on and the page touched;
otherwise it stops it, in 1.5 s where a run is begun and 0.3 s elsewhere.

**Smaller things that came with it.** The frame loop starts when the simulator has come, and its first frame takes no
time (the wait is not the run's: with the loop begun late the first step would otherwise have been as long as the wait,
or, by the browser's clock for a frame, backwards). A key let go, and V, no longer assume a simulator. Until there is
one the run's readouts, the help and the clock are hidden, so that the first chooser lies on plain ground. `#err` lies
over everything. `window.electroliner.wasm` and `.memory` are null until the first run is begun. The two page checks kept
outside the repository (the sound check and the Evanston check) now press the title's Start if the page has one, take the
line from the chooser while there is no simulator, and wait for the loading screen to go after "Start the run"; nothing
in the repository drives the page from its opening (`tools/render_sound.js` loads the sound scripts only).

Checked in Chromium driven by Playwright (drawing in software, the files from this machine). On a desktop at 1280 by
800, from a cold open: the requests made before the first run (no `electroliner.wasm` among them); Settings changed on
the title screen (Standard HUD off, landmark names off, reconstructions off) and then, by a record of every call made to
the simulator, `el_init`, `el_hide_sources(0x8000)`, `el_placards(1)`, `el_configure` in that order and no standard HUD
in the run; the run starting at its own time of day; a second run on the same line with no loading screen and no request;
the Evanston line and back (`el_line(1)` before `el_init`, the settings put to each); the free camera; the simulator
asked for once in the whole visit; the keys of the title screen; Help's three ways of closing; the sound switch from each
place; a stand-in for the music told to start and stop as above; the fetch failing twice and then succeeding. On an
iPhone 13 sideways and upright and an iPad, with touches: every part of the title screen on the screen, none over
another, nothing clipped, the three lesser buttons of one width; the dialogs upright on the upright phone; the chooser
turned as before; the back button both ways; the sound switched off on the title screen found off in the run and shown
so on the pad. The two page checks kept outside the repository, run once each against this page: both pass. Times
by the page's own clock on this machine, with the 0.2.64 build: the title screen drawn 0.06 s after the page is asked for
(0.4 s as a phone) and its buttons live at 0.14 s (0.48 s); from "Start the run" to the run's first frame 9.1 s (9.5 s as
a phone), of which the fetch from this machine is 0.1 s, building the landmarks and the line (`el_init`) 6.0 to 6.7 s and
the first view 2.7 to 3.0 s. Not run: the tests and the web build.

Left as it is, and worth knowing: the loading screen still reads "Chicago North Shore & Milwaukee Railroad", as the
chooser does; on a phone held upright the loading screen comes up upright between a chooser and a run that are turned
(it is outside the stage, as it always was); the picture is 416 px wide and is shown no larger, so on a dense screen it
is as soft there as it is in the chooser; Help is on the title screen only.

## The title screen's music: "Chicago" of 1922, sung (not yet published)

Asked: "play at moderate volume "chicago (that toddlin town) FM music (with voice for singing) during title screen".
`web/title_music.js` (new) holds the song, the arrangement, the singer and the player; `web/music.js` hands out its FM
voice (`fm`, which now returns its nodes) and its instruments; `web/sound.js` has a music input beside the master; one
`<script>` line in `web/index.html`. `web/electroliner.js` is not changed: its `titleTune` already asks for everything.

- **The rights.** The song, words and music, is Fred Fisher's, published in 1922, and Fisher died in 1942: it is in the
  public domain in the United States and wherever the term is the author's life and seventy years. Each fact, and where
  it was read:
  - *Words and music by Fred Fisher; published 1922 by Fred Fisher Inc.* The print itself (below): its cover, "Words &
    Music by Fred Fisher", "Published by Fred Fisher Inc. 224 W. 46th St. New York"; at the foot of its first page of
    music, "Copyright 1922 by Fred Fisher Inc. 224 W. 46th St., N.Y.C. International Copyright Secured. Made in U.S.A.
    All Rights Reserved", with no later year and no notice of renewal anywhere on the copy. Library records of other
    copies agree: Arizona State University (PRISM, ASU Sheet Music Collection, SM5207: "Fisher, Fred, 1875-1942
    (Composer, Lyricist)", "Fred Fisher, Inc. (Publisher)", date 1922, "Copyright Statement: No Copyright - United
    States", "Reuse Permissions: Public Domain"); the University of Wisconsin's Popular Sheet Music Collection
    (pop006808: composer and lyricist "Fisher, Fred, 1875-1942", 1922); Mississippi State University's Templeton
    collection (item 5255: the same, "New York : Fred Fisher Inc.", 1922). Wikipedia, "Chicago (That Toddlin' Town)":
    "written by Fred Fisher and published in 1922".
  - *Fisher died on 14 January 1942.* Wikipedia, "Fred Fisher": "(born Alfred Breitenbach; September 30, 1875 – January
    14, 1942)", born in Cologne, died in Manhattan; the libraries' "1875-1942" agrees.
  - *The United States.* Cornell University Library's chart "Copyright Term and the Public Domain" (as of 1 January
    2026): works first published in the United States before 1931 are "in the public domain due to copyright
    expiration".
  - *Life and seventy years.* 1942 and 70: from 1 January 2013. Fisher is the only author.
  - A recording is another matter and none was used: nothing here is taken from any recording or from any later edition
    or arrangement. Wikipedia notes that in later recordings "the lyrics have undergone a number of reworkings"; the
    words sung here are the print's.
- **The edition, and where it was read.** "Chicago (That Toddling Town)", "Popular Standard Edition", cover by Henlo,
  four pages of music numbered 2 to 5, plate "Chicago 4", the chords named over the voice for the ukulele, a chart of
  ukulele chords on the back. Read from the scans of the copy in York University's Clara Thomas Archives, John Arpin
  Sheet Music Collection (JAC004692, hdl.handle.net/10315/25784; the record gives F major, "Moderato", piano, voice and
  ukulele). ASSUMED: that this printing has the music and words as first issued; it bears the 1922 notice alone, and
  whether it is the first printing or one of a few years later from the same plates is not established (there was more
  than one: Mississippi State's copy, by its record, has a photograph of Blossom Seeley on its cover). Not reached: Mississippi State's
  copy (its file is withheld), the New York Public Library's (refused), the University of Maine's (its repository has
  closed); the Newberry's was not read. The scans are not in the repository.
- **The transcription** is in `web/title_music.js`, bar for bar as printed (`CHORUS`, `VERSE`, and the chord named over
  each beat in `CHORUS_CHORDS` and `VERSE_CHORDS`): each note's pitch, its length with the print's ties, and the
  syllable under it. The pages were drawn at 300 dots to the inch, each system cut out, and the voice's staff
  enlarged with its lines marked wherever a note's height was in doubt (the end of the chorus, "in Chicago, Chicago, my
  home town", among them); the piano's right hand, which doubles the voice, was read against it there. All 32 bars of
  the chorus and all 16 of the verse; every bar's lengths add up (a check outside the repository reads the file). The
  verse is in cut time with its syllables in triplets, the chorus in common time; the verse's last bar is three beats
  long, as printed, the fourth being the chorus's first note. Where the print offers the long notes of the verse in
  either octave, the upper is taken. Not used: the verse's second stanza; the "Patter" of 16 bars that the print adds
  after the chorus, whose words are of their time; the print's piano part (its introduction, vamp and fills), but for
  two lines of its bass that the chords imply (D, D flat, C under "life, I saw" and A, A flat, G under "wife, in
  Chicago").
- **The arrangement** is made here, for a small dance band of the song's own years: a tuba on the first and third
  beats, a banjo's chords on the second and fourth, brushes with it (a woodblock in the verse), a clarinet and a muted
  trumpet answering where the singer holds a note or rests. 176 quarter notes a minute (ASSUMED: the print says
  "Moderato"), the off-beat eighths a shade late (55 per cent of the beat: ASSUMED), triplets even. Four parts, 68 bars,
  92.7 s, and round again:
  - bars 1-4, an introduction from the verse's opening figure and the chorus's "toddling town", the band stopping to
    leave the singer's first note alone;
  - bars 5-36, the chorus, sung;
  - bars 37-52, the verse, the clarinet taking the tune as printed and the trumpet answering;
  - bars 53-68, the chorus from "On State Street", sung.
  The verse is played and not sung: its syllables go by three to a beat (a ninth of a second each at this pace), faster
  than this singer can be made to say them, and sung at a pace of its own it would take the round over two minutes. Its
  words are in the file with its notes. The band's instruments are the FM voices of `web/music.js` (the clarinet its
  clarinet with a little vibrato; tuba, banjo, trumpet and woodblock set here; the trumpet's mute a filter; the brushes
  noise).
- **The singer** is not FM. An FM voice puts its formants on harmonics of the note and cannot slide them from vowel to
  vowel as speech does, so this one is made as the formant synthesizers of speech are (Klatt, "Software for a
  cascade/parallel formant synthesizer", J. Acoust. Soc. Am. 67, 1980, read in a copy at fon.hum.uva.nl): glottal pulses
  at the note's pitch through five resonators in a row, one for each formant of the vocal tract; noise through the same
  resonators for breath (h, and the puff after p, t, k); noise through a bank of bands past them for the hiss of s, sh,
  ch, f, th and the burst of a stop; a low hum beside them for the murmur of m, n, ng and for the voice behind b, d, g.
  It stands ready as one chain of 28 nodes and is played by setting its controls ahead in time (pitch, vibrato, three
  formants and their sharpness, voicing, breath, murmur, six bands of hiss: 13,600 points a round); a sung note makes
  no node.
  - *Vowels*: the first three formants of each are the averages Peterson and Barney measured for 33 men ("Control
    methods used in a study of the vowels", J. Acoust. Soc. Am. 24, 1952, Table II, read in a copy of the paper; the
    same figures are in Cook's "Music, Cognition, and Computerized Sound", 1999). The two ends of each diphthong are
    Klatt's (his Table II), the glide left to the end of the note as singers leave it.
  - *Consonants*: their formants, the places the formants set out from into the vowel, and which bands of the hiss
    sound for each, are Klatt's Table III. A stop is a gap and then its burst; p, t, k have a breath after the burst
    (30 to 48 ms), b, d, g a hum in the gap; w, y, r, l are formants sliding across the beat; m and n a murmur that
    ends abruptly. The consonants before a vowel are taken from the end of the note before, so that the vowel begins
    on the beat. At this pace they are written as a singer runs the words together: the t between vowels a tap
    ("bottom"), a t or d before another consonant not let go ("that Billy", "could not"), and a few dropped as in
    speech ("jus' want to", "don' do").
  - *The source* is Rosenberg's glottal pulse (opening over 40 per cent of the period, closing over 16; "Effect of
    glottal pulse shape on the quality of natural vowels", J. Acoust. Soc. Am. 49, 1971: recalled, not read at the
    source) as the lips radiate it. A shelf of 12 dB above 2.6 kHz stands for the formants above the fifth, which are
    not made but which in a real tract lift what is below them (worked out here from formants at 5.5, 6.5, 7.5 kHz
    and on: 1 dB at 1 kHz, 6 at 2.3 kHz, 11 at 3 kHz; this is the "higher-pole correction" of the acoustic theory of
    speech). As first made, with no shelf and the pulse's upper harmonics eased off besides, the second and third
    formants of the front vowels came out 10 to 28 dB weaker than Peterson and Barney's; the easing was taken out and
    the shelf put in.
  - *The singing*: the pitch slides into each note from the one before over 45 to 60 ms, a phrase's first note comes
    up from a third of a semitone under, vibrato (5.6 a second, 30 cents each way, 36 on notes over a second) comes in
    0.16 s after a note of 0.4 s or more begins, the pitch wanders slowly by a few cents, a little breath stays in the
    tone, each note is evened against what its vowel gives at its pitch, long notes swell a little and taper, and a
    phrase ends with the voice dying away over 70 ms. He sings an octave under the print (D3 to F4).
  - ASSUMED, not from the tables: the unstressed vowel (540, 1350, 2450 Hz), the l of "toddl'" and the l and r that end
    a syllable, ng, k and g before a back vowel, the sixth band of the hiss (5.6 kHz, wider than Klatt's 4.9 kHz, whose
    machine stopped at 5 kHz), the bandwidths (begun as Klatt's and then set, none under 60 Hz, to bring the formants'
    levels to Peterson and Barney's), the lengths of the consonants and of the slides, the breath in the tone, the
    vibrato and the slides of pitch, and how loud each consonant is: set to come out about as far under a vowel as
    Fletcher's table of the powers of the speech sounds has it ("Speech and Hearing in Communication", 1953: recalled,
    not read at the source), the hisses and bursts 2 to 3 dB over that.
- **Checked by rendering, not by ear** (offline in Chromium from the files as the page uses them, the player's timer
  stepped by hand twenty times a second; the tools are kept outside the repository).
  - *The vowels' formants*, each vowel sung as "hVd" at 131 Hz, the pulses changed for noise so that the peaks of the
    resonators themselves can be read; aimed at and found, in Hz: heed 270/2290/3010 and 260/2277/3028; hid
    390/1990/2550 and 394/1998/2554; head 530/1840/2480 and 537/1847/2492; had 660/1720/2410 and 662/1716/2420; hod
    730/1090/2440 and 730/1074/2432; hawed 570/840/2410 and 588/823/2396; hood 440/1020/2240 and 465/1015/2277; who'd
    300/870/2240 and 295/854/2235; hud 640/1190/2390 and 637/1186/2357; heard 490/1350/1690 and 491/1348/1674. The
    largest difference is 5.6 per cent (hood's first); where two formants are near each other the peaks read a little
    towards one another.
  - *Their levels*, voiced at 131 Hz: the second formant under the first, Peterson and Barney's figure and then this
    voice's, in dB: heed 20 and 27; hid 20 and 21; head 15 and 18; had 11 and 13; hod 4 and 2; hawed 7 and 6; hood 11
    and 15; who'd 16 and 23; hud 9 and 8; heard 10 and 9. The third under the first: 24 and 26; 24 and 25; 22 and 26;
    21 and 22; 27 and 29; 34 and 37; 33 and 35; 40 and 47; 26 and 29; 15 and 17.
  - *The consonants*, each before "ah" at 220 Hz, the loudest hundredth of a second of each against its vowel, aimed
    at and found, dB under: sh 8 and 8; s 13 and 13; ch 9 and 9; t 13 and 12; k 14 and 14; f 19 and 19; th 24 and 24;
    m 10 and 11; n 11 and 11; l 7 and 7; r 5 and 6; w 6 and 6; y 6 and 7; v 16 and 15; z 14 and 13; the th of "the" 16
    and 16; b 18 and 19; d 17 and 18; p 18 and 18; g 15 and 19; j 12 and 14; h 15 and 15.
  - *The tune*: the voice alone rendered for the whole round and its pitch read on all 163 sung notes against the
    transcription: every note is the note printed (none off by a quarter tone), the mean difference 5.8 cents and the
    largest 28 (on eighth notes of a sixth of a second, where the slide from the note before is part of what is
    measured).
  - *Clicks*: where the plan has no hiss or breath sounding, what there is above 7 kHz is at most 35 dB under the
    voice, and that at the edges of a hiss.
  - *How recognisable the words are* cannot be told without ears, and is not claimed. What the renders show is that
    the vowels are where a man's vowels are, that the hisses, bursts, murmurs and slides are where the words have
    them and at the levels speech has, and that the tune is the tune. Vowels and tune alone carry "Chicago, Chicago";
    lines that go by in eighth notes ("Betch your bottom dollar you lose the blues") give each syllable a sixth of a
    second and will be the least clear. Expect the diction of an early speech synthesizer, singing.
- **The level.** "Moderate" is taken as well under the simulator's own sound at speed. The music goes in at
  `ElSound.music`, a new input beside the master (the master is shut while the menu is open and before there is a run;
  this one is shut by the sound switch alone, at once), and so through the engine's compressor. One whole round at the
  output, full scale 1: peak 0.138, rms -31.8 dB, A-weighted -36.8 dB (the introduction 0.104, -32.8, -37.7; the sung
  chorus 0.137, -31.2, -36.2; the verse 0.093, -33.7, -37.9; the last part 0.133, -31.3, -36.6). The simulator's
  running sound rendered the same way, in the cab with power on: at 15 mph peak 0.28, rms -23.9, A-weighted -36.9; at
  40 mph 0.55, -20.6, -32.1; at 80 mph 0.53, -18.8, -28.5 (from outside at 20 m: 0.18, -27.9, -38.8 at 40 mph and
  0.25, -24.9, -34.8 at 80). So the music is 11 dB under the cab at 40 mph and 13 dB under it at 80 by plain level, 5
  and 8 dB under by A-weighted level (the train's sound is mostly below 200 Hz, the music mostly above), with a quarter
  of its peak. The compressor does nothing to it but add its 0.74 dB of make-up: its gain over 24 s, in windows of a
  twentieth of a second, is +0.74 dB from the 1st to the 99th hundredth of them; no pumping. The singer is 6 dB over
  the band (A-weighted, 24 s from the chorus's beginning: -37.8 against -44.0). `LEVEL` at the head of the file sets the
  whole. A high-pass at 38 Hz stands before the output: an FM voice whose two sines are at one frequency has a steady
  push in it that follows the note's loudness, nothing to hear but counted in the peak.
- **Phones.** On a phone or tablet (a coarse pointer, as elsewhere in the sound) the tuba is made with more of its
  octave and its twelfth: 64 per cent of its energy is then above 180 Hz, where it is 27 per cent on a computer, and
  through a 180 Hz high-pass (standing for a small loudspeaker) it is at -37.1 dB, 4 dB under the whole of the music
  heard the same way.
- **Starting and stopping.** `titleMusic.start()` makes or resumes the page's one AudioContext through
  `ElSound.start()` (it needs neither the simulator nor a run), does nothing while the sound is switched off or while it
  is already playing, and otherwise plays from the top of the piece: each start is a fresh playing. It asks for
  `navigator.audioSession.type = 'playback'` as `web/electroliner.js` does, so that an iPhone's silent switch does not
  mute it if it is started first. `titleMusic.stop(seconds)` fades over that time: what is to sound during the fade
  and the stopping of every source at its end are both set at once on the audio clock, so that the fade is whole and
  ends though the page be busy starting the simulator; then every node made is disconnected, by a timer and also at
  the first picture drawn after the fade's end, which comes before the simulator's own first picture. A start during a
  fade ends the fading one at once, so there are never two. `titleMusic.playing` says which. A page out of sight is
  silent and takes the piece up where it stood when it comes back. Notes are set 0.45 s ahead by a timer every 0.05 s.
- **Cost.** 48 nodes stand while it plays (the singer 28, the rest buses, the band's places and the brushes); each of
  the band's notes is four nodes (six with vibrato) until it ends, and at the busiest moment 142 are alive by its own
  count, against the 113 that the engine itself keeps before a run.
- **The page itself, run once in a browser** with every connect and disconnect watched (a cold load, the 0.2.64 build
  of the simulator): no AudioContext before the first click; after a click on the title screen one context, the music
  heard at the engine's music input; the sound switched off, silent, its playing ended and the nodes that can reach the
  loudspeaker back to the engine's own 113 and its running sources to 29; switched on, it plays; seven presses of the
  switch in half a second, back to 113 and 29; it plays on in the chooser; "Start the run" fades it, and at the
  simulator's first frame with its sound open none of the music's nodes reaches the loudspeaker; the menu opened in
  the run, and the sound switched off and on there, do not start it. No error on the console.
- **Round again.** The repeat begins as the top does: rendered across the join, the first 4.8 s of the second round
  against the first 4.8 s of the piece correlate 0.998, and the level does not step. (A note of one of the band's FM
  voices is not sample for sample the same in every rendering: in the long render some of the tuba's notes at the join
  correlate 0.92 to 0.99 with the same notes rendered afresh, their beginnings within a tenth of a millisecond. The
  cause was not found; ASSUMED the two oscillators of the voice of `web/music.js`, as the browser starts them. It is
  the same for the churches' music and was left.)
- **Sourced:** the tune, rhythm, harmony and words (the 1922 print); the vowels' formants (Peterson and Barney); the
  diphthongs, the consonants' formants and hiss, the plan of the synthesizer and the upper two formants (Klatt). **Made
  here:** the arrangement and every note of the band. **ASSUMED:** the pace and the lilt; that the printing read is as
  the first; everything listed as assumed under the singer; that a phone is heard through its own small loudspeaker.
  **Not done:** the verse sung; the patter; a second stanza.
- `tools/bump_version.py` stamps the new script line with the others as it stands (its pattern for `music.js` also
  matches `title_music.js`).

## Render quality: four levels, what each holds and draws, and the memory each is meant to keep to (not yet published)

The owner asked (22 December 2026) for a render quality setting, Low, Medium, High and Ultra, "our current (unlimited)
settings will be ultra and will be the default", the lower levels choosing simpler forms sooner, drawing things in detail
less far or not at all, leaving out details too small to tell ("be careful though because lighted windows can be seen from
very far off") and holding less memory; then for a slider with the levels ticked above it and each level's memory target
ticked below; and for the far street trees to be all there at Ultra and thinned only at the lower levels.

**Where it is.** `src/quality.h` is the list of what a level sets and `src/quality.cpp` the table of the four. Every
draw-distance test in `sim_draw` and every choice made when a section, a building or a landmark is built reads
`quality()`; the constants `LOAD_AHEAD`, `LOAD_BEHIND`, `FAR_RADIUS`, `FAR_REACH`, `LOD_NEAR`, `BUILDING_NEAR`,
`STATION_REACH` and the figures written into `sim_draw` are gone, and Ultra's row has their values. `sim_quality(level)`
(`el_quality` in the page) sets the level: before `sim_init` it is only a stored number that the build then reads, so a
phone on Low never builds or holds the heavy scene; after it, everything built to the old level is let go and built again
at once. The tools and the tests take `QUALITY=0..3`.

**Ultra is the rendering as it was.** Twenty pictures (the Loop at Lake Street, Graceland, Loyola, open country at
31.1 mi and Milwaukee; 10 a.m. and 10 p.m.; the cab and the free camera) are the same in every pixel as the work branch
before the change, with the same draws, triangles, vertices and mesh held.

**New points of adjustment** (none of them used at Ultra):

- *A section has two forms.* Lean, beyond `fullAhead` and `fullBehind` of the train along the line, it keeps the ground,
  the streets and their lamps, the wire and its supports, the bridges and platforms, every building and every tree, and
  simplifies what cannot be told from there: a building near the track has the bare panes of its windows, where the
  windows themselves will stand and lit as they will be, on every wall but the one turned from the track (no surrounds,
  sash bars, band course, chimney or shops seen into); parked cars are two boxes; a tree is one lump on a three-sided
  trunk (bare, without its twigs); the ties are one strip of their mean colour; a share of the plain grave slabs is left
  out; the buildings' yard lamps cast no pools (lamplight fades out 380 m from the eye). It is built again in full when
  the train comes within `fullAhead`. Round the Loop every section of the round is in full while the train is anywhere on
  it (a southbound train is up to 650 m from the place the line has at its distance).
- *A section in two parts.* At a level that has lean sections, what both forms share (the ground, streets, wire,
  bridges, water: `Section::base`) is built apart from what differs (the tracks, the side tracks, trees, grave markers,
  parking lots, buildings) and kept when the section changes form. The streets cut into the ground are over two fifths of
  a section's building time in the city, so a change of form costs about a quarter of a build. Built so and changed
  from lean to full, the twenty pictures are again Ultra's in every pixel (`SPLITTEST`).
- *The landmarks' near forms made as the eye comes near* (within `landmarkMake` of where they are drawn, nearest first,
  one a frame; let go `landmarkDrop` beyond): Ultra holds all 212 from the start, 1.45 million triangles; the other
  levels only those about the train. The Lindbergh Beacon, which is made with the Palmolive Building's near form and seen
  from any distance, is made at the start at every level.
- *A landmark's far form standing in the near layer* between `towerNear` and 4500 m, with the scene's own haze (beyond
  4500 m it is in the far layer with the sky, as before).
- *A building's trim by its distance from the track and by its storey* (`trimNear`, `trimLevels`), *its shops seen into*
  (`shopNear`), *no windows on the wall turned from the track* (`backWindows`), *parked cars in three forms* (as the
  moving ones are, about 390 triangles; a plain body with its glass, 72; two boxes, 20), *trees in two* (`treeNear`),
  *the plain grave slabs thinned away from the track*, and *the street and yard trees beyond 430 m of the track kept by
  a share that tapers* from the old limit to 410 m beyond it (`treeFarShare0`, `treeFarShare1`; 960 m at the Sedgwick
  and North Avenue turns; which trees stay goes by each one's place and seed; trees in a cemetery or a park are not
  among them and all stay).

**What each level sets** (metres):

| | Low | Medium | High | Ultra |
|---|---|---|---|---|
| sections held ahead of the train, behind it | 2800, 900 | 3600, 1400 | 4500, 1600 | 4500, 2000 |
| of them in full ahead, behind (lean beyond) | 900, 900 | 1500, 1400 | 2200, 1600 | all |
| tiles of far ground, from the train (1250 from the track at every level) | 3600 | 5500 | 7000 | 7000 |
| landmarks' near forms | made within 3300, let go at 3900 | 4100, 4700 | 4800, 5400 | all held |
| a landmark's near form drawn within (its far form beyond) | 3000 | 3800 | 4500 | 4500 |
| a depot's or church's rooms seen through its glass | 600 | 800 | 1000 | 1000 |
| the Evanston line's station houses whole and seen into | 700 | 900 | 1200 | 1200 |
| the open lattice of towers and catenary bridges (solid members beyond) | 740 | 1110 | 1665 | 1665 |
| the stations' parts | 3000 | 5000 | 9000 | 48,000 |
| other trains; their poles; their glass | 1500; 800; 600 | 2500; 1100; 900 | 3500; 1500; 1200 | 3500; 1500; 1200 |
| road vehicles | 800 | 1200 | 1600 | 1600 |
| a building's windows on every wall, within this of the track (of the southbound line round the Loop) | 120 (90) | 180 (120) | 230 (150) | 230 (150) |
| the windows' surrounds and sash bars, the band course, the chimney: within, and up to storey | 50, 10 | 80, 14 | 120, 20 | all |
| windows on the wall turned from the track | no | yes | yes | yes |
| shops seen into, within | 60 | 110 | 230 | 230 |
| parked cars as the moving ones are within; plain bodies to; boxes beyond | 70; 200 | 120; 400 | 200; all the rest | all |
| trees with their full crown, within | 120 | 300 | all | all |
| street and yard trees beyond 430 m: the share kept at 430 m, at 840 m and beyond | 0.7, 0.08 | 0.9, 0.2 | 0.9, 0.5 | all |
| the plain grave slabs: all within; the share kept beyond | 150; half | 250; three quarters | all | all |
| a lean section's grave slabs | a third | half | all | |

The same at every level, because a motorman needs them or because they are lights: the crossing gates and wigwags
(2500 m), the block and siding signals and their lamps (2500 m), the speed boards (1500 m), the headlights and markers of
other trains (2500 m, whether or not the train itself is drawn yet), the CTA's marker lamps (1200 m), road vehicles'
lamps (700 m) and flashing lamps (900 m), the street signals' lamps, lamplight (380 m), every lit lamp and lit window of
whatever is drawn, the landmarks at any distance with their floodlit tops, and the Lindbergh Beacon.

**How a change takes effect.** At once: the sections about the train, the tiles and (where the level holds them all) the
landmarks are let go and built again in the call. The owner later allowed a restart of the run instead; the change in place was already made and is what is
there. Measured in the web build under Node (the same program a browser runs), standing at Clark and Lake: Ultra to High 4.7 s, High to Medium 3.5 s, Medium to Low 2.9 s, Low to Ultra 5.0 s;
in Chromium without a graphics card, where the meshes are also handed to a software renderer, 8 to 16 s; a phone will
take two or three times Node's figures. The page says "Building the scene again…" and stands still meanwhile. Nothing
leaks: `sim_mesh_count()` counts what comes and goes (the world's meshes, and the landmarks' near forms where they are
not all held) and the tests' checks use it. `el_init` itself is shorter at the levels that do not make every landmark at
the start: 4.0 to 4.7 s at the lower levels against 6.4 s at Ultra.

**The page.** Settings has a Render quality slider of four stops at the top, each level's name over its stop and under
it the level's memory target (300, 400, 500 and 700 MB); the names and figures are set out over the travel of the
thumb's middle, so each stands exactly over or under its stop. The choice is kept in `localStorage`
(`electroliner.quality`), Ultra until chosen, on every device. A dim line under the slider says what is held now once
there is a simulator (a dash until then). The level goes to the program through the page's `toSim('el_quality', level,
true)`: an early setting, put to the program after it is instantiated and before `el_init`, so nothing is ever built to
another level.

**What "held" is.** The page counts what it can: the program's own memory (`memory.buffer.byteLength`, which only grows)
and the vertex and index data of every mesh handed to the graphics card and not yet let go (20 bytes a vertex, 4 an
index): `window.electroliner.heldBytes()`. No browser will say how much memory is free, and its own overhead (the page,
the graphics driver's copies) comes on top. `tools/held_memory.js` runs the web build under Node without a picture and
keeps the same count over a drive. The Electroliner at full power from Roosevelt Road through the Loop to Howard Street,
the heaviest stretch of the line, and from Dempster Street out over the Skokie Valley:

| | Low | Medium | High | Ultra |
|---|---|---|---|---|
| most held, Roosevelt Road to Howard (the program, the meshes) | 270 MB (67, 203) | 366 MB (97, 269) | 435 MB (97, 338) | 636 MB (155, 481) |
| most triangles in a frame on that run | 3.91 million | 5.48 million | 7.03 million | 9.11 million |
| most held from Dempster Street northward | 120 MB | 133 MB | 173 MB | 316 MB |
| the memory target under the slider | 300 MB | 400 MB | 500 MB | 700 MB |
| frames in which a section was built; their middle and longest; together | 217; 48, 215 ms; 11.6 s | 199; 38, 171 ms; 8.5 s | 196; 43, 134 ms; 9.4 s | 105; 81, 146 ms; 8.1 s |

The targets are the measured peaks rounded up, with a tenth or so to spare (the scene as made for 0.2.64, with every far
street tree and the cemeteries filled, is what was measured). They
hold for a visit begun at that level: the program's memory never shrinks, so a visit begun at Ultra and turned down to
Low holds Low's meshes and Ultra's 155 MB of program (340 MB at Clark and Lake) until the page is loaded again. At the
lower levels a section is built twice (lean, then in full as the train nears), so there are about twice as many frames
with a build in them, each shorter, and more building in all: a twentieth to two fifths more in these runs (the machine
was shared with other work, so the times are rough).

**Measured at the five places** (`VIEWCOST`: what a frame hands the graphics card, nothing culled before it; the free
camera 200 m to the side of the track, 40 m up). Triangles a frame and their share of Ultra's; the draws; the mesh held:

| place and view | Low | Medium | High | Ultra |
|---|---|---|---|---|
| the Loop, Lake Street (6.2 mi), the cab, 10 a.m. | 3,607,638 (41 %); 1674; 190 MB | 5,243,179 (60 %); 2014; 267 MB | 6,644,243 (76 %); 2246; 337 MB | 8,714,549; 2226; 476 MB |
| the Loop, Lake Street (6.2 mi), the free camera, 10 a.m. | 3,752,937 (42 %); 1772; 198 MB | 5,445,663 (62 %); 2188; 276 MB | 6,761,555 (77 %); 2430; 340 MB | 8,831,971; 2412; 480 MB |
| Graceland Cemetery (12.2 mi), the cab, 10 a.m. | 2,165,088 (43 %); 503; 125 MB | 2,918,058 (58 %); 714; 158 MB | 3,814,172 (75 %); 868; 208 MB | 5,072,975; 846; 329 MB |
| Graceland Cemetery (12.2 mi), the free camera, 10 a.m. | 2,316,994 (45 %); 563; 132 MB | 3,041,486 (59 %); 787; 164 MB | 3,913,308 (76 %); 945; 212 MB | 5,174,609; 924; 333 MB |
| Loyola (15.2 mi), the cab, 10 a.m. | 1,791,003 (42 %); 526; 106 MB | 2,540,893 (60 %); 714; 143 MB | 3,334,475 (79 %); 847; 181 MB | 4,236,721; 819; 286 MB |
| Loyola (15.2 mi), the free camera, 10 a.m. | 1,876,671 (44 %); 522; 113 MB | 2,616,933 (61 %); 710; 146 MB | 3,378,269 (79 %); 829; 183 MB | 4,283,609; 803; 288 MB |
| open country (31.1 mi), the cab, 10 a.m. | 532,624 (51 %); 329; 51 MB | 693,099 (67 %); 445; 58 MB | 904,675 (87 %); 542; 68 MB | 1,041,883; 516; 154 MB |
| open country (31.1 mi), the free camera, 10 a.m. | 574,140 (53 %); 345; 51 MB | 734,699 (68 %); 464; 58 MB | 942,589 (87 %); 566; 68 MB | 1,084,649; 540; 154 MB |
| Milwaukee (92.6 mi), the cab, 10 a.m. | 1,610,263 (46 %); 574; 101 MB | 2,132,372 (61 %); 729; 125 MB | 2,794,071 (80 %); 842; 157 MB | 3,492,138; 830; 263 MB |
| Milwaukee (92.6 mi), the free camera, 10 a.m. | 1,677,099 (47 %); 615; 107 MB | 2,242,496 (63 %); 785; 130 MB | 2,864,391 (80 %); 901; 159 MB | 3,562,056; 890; 265 MB |
| the Loop, Lake Street (6.2 mi), the cab, 10 p.m. | 3,813,576 (43 %); 1619; 190 MB | 5,394,117 (61 %); 1856; 267 MB | 6,806,443 (77 %); 2046; 337 MB | 8,876,749; 2017; 476 MB |
| the Loop, Lake Street (6.2 mi), the free camera, 10 p.m. | 3,941,739 (44 %); 1780; 198 MB | 5,529,543 (62 %); 2036; 276 MB | 6,857,055 (77 %); 2225; 340 MB | 8,927,471; 2199; 480 MB |
| Graceland Cemetery (12.2 mi), the cab, 10 p.m. | 2,217,702 (44 %); 546; 125 MB | 2,938,732 (58 %); 726; 159 MB | 3,807,212 (75 %); 853; 208 MB | 5,066,817; 824; 329 MB |
| Graceland Cemetery (12.2 mi), the free camera, 10 p.m. | 2,370,610 (46 %); 601; 132 MB | 3,060,702 (59 %); 788; 164 MB | 3,905,964 (76 %); 932; 212 MB | 5,168,067; 904; 333 MB |
| Loyola (15.2 mi), the cab, 10 p.m. | 1,798,191 (43 %); 507; 107 MB | 2,509,379 (60 %); 659; 143 MB | 3,268,081 (78 %); 778; 181 MB | 4,172,019; 746; 286 MB |
| Loyola (15.2 mi), the free camera, 10 p.m. | 1,870,207 (44 %); 498; 113 MB | 2,572,539 (61 %); 652; 146 MB | 3,323,113 (79 %); 768; 183 MB | 4,229,389; 739; 288 MB |
| open country (31.1 mi), the cab, 10 p.m. | 534,000 (52 %); 335; 51 MB | 690,279 (67 %); 441; 58 MB | 898,683 (87 %); 530; 68 MB | 1,035,891; 504; 154 MB |
| open country (31.1 mi), the free camera, 10 p.m. | 575,516 (53 %); 351; 51 MB | 731,879 (68 %); 460; 58 MB | 936,597 (87 %); 554; 68 MB | 1,078,657; 528; 154 MB |
| Milwaukee (92.6 mi), the cab, 10 p.m. | 1,592,089 (46 %); 591; 101 MB | 2,079,846 (61 %); 702; 126 MB | 2,729,559 (80 %); 784; 157 MB | 3,429,126; 768; 263 MB |
| Milwaukee (92.6 mi), the free camera, 10 p.m. | 1,741,929 (50 %); 647; 107 MB | 2,190,826 (63 %); 754; 130 MB | 2,800,715 (80 %); 841; 159 MB | 3,498,584; 825; 265 MB |

So High is about three quarters of Ultra in the city and nearly nine tenths in open country; Medium three fifths and two
thirds; Low a little over two fifths in the city and a half in open country, holding two fifths of Ultra's mesh in the
Loop and a third in open country.

**Low is not a third in the city**, which was the aim where the frame is heaviest. What stopped it, in the Loop at Lake
Street (Ultra 8.7 million): the landmarks, 0.72 million, are the same at every level, because their far forms (made
for the skyline miles off: a pane to every four storeys) are darker in tone than their near forms and show it nearer
than about 3 km, and every landmark about the Loop is nearer than that; the other trains, 0.3 million, have no simpler
form; and the elevated structure of the other lines, 0.5 million, was left as it is because the southbound train runs
on one of them. The sections alone are about a third of Ultra's through the city.

**What is given up**, plainly. At Low and Medium the city's lit windows ahead begin where the sections do (2.8 and
3.6 km, not 4.5); looking back from the train the scene ends 900 m behind at Low (1400 m at Medium, 1600 m at High,
2000 m at Ultra); a landmark changes from its far form to its near one at 3 km at Low, where the change of tone can be
seen; at Low a building's windows above the tenth storey and more than 50 m from the track are bare panes, shops are
seen into only within 60 m, and the wall of a building turned from the track has a lamp or two and no windows, which a
free camera behind it will see. The free camera's own buildings (`World::roam`) are as before at every level.

**The far street trees.** Ultra draws them all. At Kenosha (60.6 mi) from the cab's place the three lower levels cannot be
told from Ultra; from the free camera 350 m from the track the streets beyond the old limit keep a good part of their
trees at Medium and a thin remnant at Low, with single-lump crowns: thinned, not bare.

**Left for another hand:** the sections are not tested against the view (from the Loop's cab about a sixth of the
triangles handed over reach the picture), nor are the landmarks; that saving belongs to every level alike. The far
forms of the landmarks would need lighter panes to stand in nearer. Not run here: the tests.

`tools/shot.cpp`: `QUALITY`; `VIEWCOST_PARTS` now also says what the frame drew by kind and how long each step of a
section's build took; `LMTRIS` (the landmarks' triangles by distance from a place); `SECTIONTRIS` with `SECTIONFORM=1`
or `2` (every section's triangles in full or lean at the level in use: a frame anywhere on the line can be added up from
the two lists); `SPLITTEST`.

## Trailer trucks bend at the coupling (not yet published)

**What was wrong.** The tractor and van semi-trailer was one rigid mesh 14.8 m long, placed by its middle and turned to
the street's heading, which eases from one piece of a street to the next: round a corner it swung like a plank. At the
corner of the track street in Milwaukee (s 150,550 m, about mile 93.5: the sharpest true corner of a main street near
the line, about 85 degrees) the middle of its trailer's axles ran 3.7 m outside the line the vehicle itself took, and
the tail swept across both tracks.

**What was done** (`src/traffic.cpp`). The semi is two meshes: the tractor (cab, frame, coupling plate, its wheels and
headlamps) and the trailer (the van, its floor, frame, bar, legs, wheels and tail lamps), built about its kingpin. The
kingpin is taken to stand on the coupling plate over the tractor's rear axle, 2.60 m ahead of the vehicle's middle
(the plate's own middle is 2.5 cm from that); the trailer's axles, the middle of the two, are 8.55 m behind it. Both
ASSUMED from the model as it stood, not from a maker's drawing. Every figure of both parts is the one it had in the one
mesh, so together and straight they stand where they did: a semi on a straight street near Dempster Street, rendered
by the build before and by this one from the same place, differs in 55 of 480,000 pixels, all at the truck's edges
(the street there is a hundredth of a degree from straight).

The tractor is drawn at the vehicle's place and heading as before. The trailer is turned about the kingpin to point
at it from a place on the line the vehicle itself took, behind it: first the place where the vehicle's middle stood
when it was 5.95 m further back along its street (as far as the axles are behind the middle), then, because the line
bends between and that place is nearer the kingpin than the trailer is long, the place that much further back again
(3.5 m at most). So the trailer's wheels keep to the truck's own lane, its body cuts the inside of a corner a little,
and nothing is carried from one step to the next: the same at any frame time, still while the vehicle stands, straight
when a vehicle comes on to its street. It is tilted to the street as the tractor is. After dark the two red tail
lamps' glow is a mesh of its own and goes with the trailer; the headlamps and their beams stay with the tractor.
Where a street's line turns at a jump the trailer is held to 75 degrees from the tractor. One more draw for each semi
in view, and two looks along its street.

**Tried first, and not kept.** (1) A real trailer's own motion: its axles dragged after the kingpin and never sliding
sideways, so that with a the angle at the coupling and L the 8.55 m, da/ds = -sin(a) / L along the street. It is
smooth and true, and at the Milwaukee corner the angle reached 42.5 degrees and the trailer's axles ran 4.4 m inside
the truck's own line: across the kerb lane, where cars are parked. A real driver takes such a corner wide to bring the
trailer round; these vehicles keep to their lane, so the trailer has to as well. (2) The place on the line exactly
8.55 m from the kingpin: the axles keep the line to a few centimetres, but at a sharp corner that place comes round
the corner in a rush and the trailer whipped straight (16 degrees in a metre of travel). The one step above turns the
trailer about as fast as the tractor itself turns (11 degrees a metre at that corner).

**What it comes to** (`SEMIPIC`, a semi put by itself on a street and followed round a bend at 30 steps a second):

| where | the bend | most at the coupling | the axles from the truck's own line |
|---|---|---|---|
| Milwaukee, the track street's corner (s 150,550), turning right | about 85 degrees in 12 m | 28 degrees | 1.3 m outside at most (rigid: 3.7 m) |
| the same corner the other way | about 85 degrees | 18 degrees | 1.0 m |
| Milwaukee, s 146,870, 137 m from the track | 65 degrees over four points | 24 degrees | under 0.1 m |
| s 14,981, 468 m from the track | 45 degrees at one point | 36 degrees | 0.2 m |
| s 11,685, 327 m from the track | a dog-leg, about 45 degrees one way and back | 38 degrees, then 27 the other way | 0.2 m |
| s 63,225, 628 m from the track | 73 degrees round a curve of 30 m | 12 degrees | under 0.1 m |

Thirty-eight degrees is the most seen at a real bend; the trailer is straight again within about 10 m of the bend's
end. Vehicles do not turn at junctions (each keeps its street), so there is no turning across a waiting vehicle; the
only sharp corners are bends of a street itself.

**Left alone.** Everything a vehicle does: its spacing, speeds, lanes, the rule at a level crossing, where it is taken
to be for sound and for the gates. It is still one vehicle 14.8 m long on its street. Parked vehicles, the bus and
the fire engine are as they were. Moving vehicles have one form at every level of render quality, so the semi bends
at all of them (looked at on Low and Ultra).

**Seen and not changed.** Fourteen main streets' lines double back on themselves at a point (streets 18, 20, 95, 99,
107, 108, 142, 152, 158, 172, 177, 186, 205 and 212 of the main line's scene, `SEMIBENDS=150`; some within 25 m of
the track at s 24,441, others 60 to 140 m from it at s 8,584, 9,556, 10,566 and 13,847): every vehicle on them turns
about on the spot there, as before; a semi's trailer is held at 75 degrees for the few metres its axles take to come
round, first one side then the other, and is within 10 degrees of straight 5 m on. At the Milwaukee corner the kerb lane runs through the first car parked beyond the corner,
for every moving vehicle as before. The red glow of the semi's tail lamps is drawn 0.37 m below the lamps modelled on
the trailer (where it was before), and a vehicle's lamps' glow is drawn level even on a sloping street.

`tools/shot.cpp`: `SEMIBENDS=degrees[,s0,s1]` (the main streets' sharp bends); `SEMIPIC=hour,street,point,dir[,height[,ahead]]`
with `SEMIPIC_AT`, `SEMIPIC_EYE`, `SEMIPIC_EVERY` (a semi alone on a street: its coupling's angle along the way, how
far the trailer's axles ran from the truck's line, pictures); `SEMI_RIGID=1` (the trailer straight behind, as it was);
`SPOTW_SEMIS=metres` (with `SPOTW`: the semis near the eye). Not run here: the tests and the web build.

## Computer-run trains keep the speed restrictions; restrictions on every track with a service (not yet published)

The owner: "AI trains obey speed restrictions, and speed restrictions for all tracks with services (no need for detailed
speed restrictions for "detail" tangential lines running off into the distance)."

**How the computer's trains ran.** Three families, none bound as the player's train is.
- *The North Shore's trains of the timetable* (`src/nsl.cpp`) were placed by the clock alone: between two stops the one
  speed that filled the time, got up and lost over the first and last sixth of it, whatever the track. No restriction held
  for them on either line: 28 mph round the Loop's curves, 57 through North Chicago Junction.
- *Its branch trains* (`src/branch.cpp`: the Shore Line locals, the Mundelein trains, the Lake Bluff car) the same, at up
  to 45 mph between any two stops.
- *The CTA's trains.* On the middle pair (the North-South route) the line's restriction where the front was and at four
  places in the 160 m ahead. On a course (`src/cta.cpp`) the generator's own figure for the curve under the front
  (1.1 m/s2 sideways; nothing for a crossover's points but what their curve gave) and, where the front was on one of the
  line's tracks, the line's restriction there and for 210 m ahead. Nothing held for the cars behind the front, so a train
  got up speed as soon as its front was off a curve; and a train keeping ahead of the player's or a North Shore train was
  let make 2.5 m/s more than the train behind it, whatever the restriction.
- *Tracks that carry a service and had no restriction* but the generator's curve figure: the Union Loop's Inner track in
  Wells and Van Buren Streets and the connections at Towers 18, 12 and 8 (points not marked as the line's own tracks);
  Lake Street's line west of Tower 18; the Metropolitan's west of Tower 8 and the track into Wells Street Terminal; the
  Ravenswood branch west of Clark junction; the Evanston line north of Howard Street as the main line sees it; the Kenwood
  and Stock Yards branches and their pocket tracks at Indiana Avenue; the 13th Street incline. And none of any kind: the
  Shore Line Route from Lake Bluff to Tenth Street and the Mundelein branch, for the branch trains; and every track of
  the line itself, for the timetable's trains.

**The audit, before.** `tools/shot.cpp`, `TRAINS=6,9` with `OLDLIMITS=1` (the trains run as up to 0.2.64): every tenth of
a second, each train's speed against the lowest restriction under the whole of it, as the table now stands. "Over": by
more than 1 mph, what the player's train is warned at. "Places": stretches of 200 m of the line, or 150 m of a course,
where any train was over. A weekday, 6 to 9 a.m., no train of the player's.

| trains (main line; in brackets the Evanston line) | train-hours moving | over | over by 5 mph and more | worst | places |
|---|---|---|---|---|---|
| North Shore, on the 'L' | 11.9 (11.9) | 4,885 s, 11% (4,652 s) | 3,009 s (2,978 s) | 35 mph in a 15 at the North Avenue curves (40 in a 15 at Tower 18) | 46 (45) |
| North Shore, north of Howard Street | 12.0 (3.3) | 2,242 s, 5% (752 s) | 1,500 s (none) | 105 mph in a 30, No. 402 at South Upton; 57 in the 15 of North Chicago Junction (34 in a 30) | 89 (15) |
| CTA North-South, the middle pair | 25.3 | 2,590 s, 3% | 1,576 s | 31 mph in a 15, the Sheridan Road curves | 7 |
| CTA on courses, on the line's own tracks | 51.3 (55.4) | 14,934 s, 8% (15,320 s) | 8,894 s (9,087 s) | 41 mph in a 15 | 171 (182) |
| CTA on courses, on tracks of their own | 24.4 (22.0) | 30,454 s, 35% (35,551 s, 45%) | 21,794 s (25,491 s) | 41 mph in a 15 | 112 (108) |
| North Shore branch trains | 2.9 | 1,163 s, 11% | 989 s | 41 mph in the 15 of North Chicago Junction | 60 |

Where, for the most part. The North Shore's trains: round the Loop (each 200 m of it 160 to 270 train-seconds over, by
up to 13 mph); the curves at North Avenue and Sedgwick Street (over by 16 and 11 mph); North Chicago Junction (over by
up to 42); Edison Court's 10 mph (over by 21); the Oakton Street curve (over by 29); South Upton to Lake Bluff; the last
300 m into Milwaukee (over by 9). The North-South trains: the Sheridan Road curves. The courses, on the line's tracks:
the curves at 40th Street and the junction at 17th Street on the South Side, the curves at North Avenue, Sedgwick and
Chicago Avenue, Clark junction; on their own: the Metropolitan's tracks west of Tower 8 and the Inner track round the
Loop (9,877 s of the Metropolitan's 6.3 train-hours on its own rails), Lake Street's west of Tower 18 (6,066 s of 3.9
hours), the Stock Yards and Kenwood branches (5,293 s of 2.1 hours; 3,043 s of 1.9), the track into Wells Street Terminal
(3,271 s of 1.8). Much of it is the whole-train rule: a train of six cars is 91 m long, and by the time its last car
was off a 15 mph curve its front was making 28 mph.

**The restrictions.** One principle: *on the line's own running tracks the computer's trains keep exactly what the
player's train is shown*, by the class of train (`ZONES`, `SPOTS` and the curve rule in `src/sim.cpp`, sources in
docs/REFERENCES.md, "Speeds"; `sim_line_limit`), so that the two agree wherever they share a track. Nothing was added
there but figures for diverging moves the player's train does not make: the turnouts of a passing track, and where a
course leaves or joins one of the line's tracks by a switch. On every other track, the rows of `RESTRICTIONS`
(`src/limits.cpp`: whose trains, the place as a box on the map, the figure, the source) and *the same curve rule* applied
to the course's own line: its direction 30 m back and 30 m on, about 1.3 m/s2 sideways, in steps of 5 mph, never under
10, nothing for a curve good for more than 55 (`limit_curve`, which `src/sim.cpp` now calls too: one rule). The
generator's own curve figure (`CtaPathPt.v`) is no longer used but to start a train; `tools/build_cta_paths.py` was not
run and nothing was regenerated. No rule book of the Rapid Transit's or the CTA's of about 1950 was found, nor the North
Shore's instructions for its branches: every figure below is ASSUMED but the two with a source.

| whose trains | where | mph | source |
|---|---|---|---|
| every train on the line's own tracks, both lines | as the player's train is shown: 35 (North Shore) or 45 ('L' cars) on the 'L', 15 round the Loop, 45 from Wilson Avenue; the places north of Howard Street and Milwaukee's streets and terminal; Linden's 15, Greenleaf Avenue's 15; each curve by its radius | | Employee Time Table No. 58 and Horachek, as before (docs/REFERENCES.md); the Loop's 15 and the curve rule ASSUMED there |
| a North Shore train that takes a passing track | through its turnouts, from the points to the last car off them | 15 | ASSUMED: a diverging move through a turnout |
| every course | the Union Loop where it is not the line's own: the Inner track in Wells and Van Buren Streets, the connections at Towers 18, 12 and 8, the Ravenswood's two crossovers of the Inner Loop | 15 | ASSUMED: the line's own figure round the Loop |
| Lake Street | its two tracks from Tower 18 to the river, with their crossover | 15 | ASSUMED: an interlocking's switches |
| every course | the Lake Street bridge and the Metropolitan's bridges over the South Branch (drawbridges) | 15 | ASSUMED: no figure for the 'L''s drawbridges was found |
| the Metropolitan, the Wells Street Terminal trains | the Metropolitan's tracks from Tower 8 to the river (the junction's leads, the reverse curve at Market Street) and its crossovers west of the river | 15 | ASSUMED |
| Evanston Express | the switches of the middle pair north of Chicago Avenue; its crossover back to the outer track east of Halsted Street; its crossover to the middle pair south of Fullerton | 15 | ASSUMED: a diverging move |
| Ravenswood | Clark junction: onto the branch across the other three tracks, and off it onto the southbound track | 15 | ASSUMED: a diverging move through a junction and over its crossings |
| Evanston shuttle | its crossover north of Howard Street | 15 | ASSUMED |
| North-South (the South Side courses) | the junction at 17th Street where the incline leaves the 'L' | 15 | ASSUMED |
| Kenwood, Stock Yards | Indiana Avenue: each shuttle's pocket track and its switches | 15 | ASSUMED |
| Lake Street, the Metropolitan, the Ravenswood branch, the Evanston line seen from the main line, the 13th Street incline | the general figure of each line's own track | 45 | ASSUMED: the 'L''s 45 for these cars, as `ZONES` has it (the computer's trains make 38 at most) |
| Kenwood, Stock Yards | the general figure of each branch | 25 | ASSUMED: shuttles of two cars with a station every 300 m |
| the Shore Line locals | North Chicago Junction: under the C&NW, through the junction and its station | 15 | Employee Time Table No. 58 (1956): North Chicago Junction 15, as on the main line |
| the Mundelein trains, the Lake Bluff car | the branch's tracks through South Upton, over the C&NW's crossing and to the Lake Bluff platform | 30 | Employee Time Table No. 58: South Upton Junction to Lake Bluff 30, taken for the branch's tracks beside the main line's |
| the Shore Line locals, the Mundelein trains | the general figure of each route | 45 | ASSUMED: the speed its trains are run at (data/nsl_branches_1950.json) |

The owner's exception is kept: where a course runs off as scenery (Lake Street west of the river, the Metropolitan west
of its crossovers, the Ravenswood branch, the Kenwood and Stock Yards branches, the Evanston line from the main line, the
branches of the North Shore) there is the one general figure and the restriction at the junction; the curve rule,
which is no table, holds there as everywhere. `LIMITTABLE=1 build/shot` lists the rows, then along every course the
stretches of one figure with the place each begins, then the line's own two tracks.

**How a train keeps them.** A restriction binds the whole train: at or under the figure when the front reaches it,
held until the last car is clear.
- *CTA trains on a course.* Each course has its table, made once for the line in use (`course_limits`): the figure at
  each of its points, and the most the front may make there if it is to be down to every lower figure ahead, braking
  at four fifths of its service rate (0.68 m/s2). Each step a train makes no more than the lowest figure anywhere from
  its last car to where its front will be when the step is done, and no more than that braking curve allows. Its own 38
  mph, its 0.65 m/s2 to get up speed and its braking are as they were. Keeping ahead of a faster train behind still
  lets it pass 38, never a restriction.
- *CTA North-South trains* the same on the middle pair, from the line's table kept by the 5 m (`limit_line_cap`).
- *The North Shore's trains of the timetable.* Each run from stop to stop is worked out against the restrictions for
  the whole length of the train (`run_make`, `src/limits.cpp`; places 5 m apart, 10 m on a run of over 30 km): the train
  gets up speed as its cars do (the figures the player's trains have, `src/train.h`: steel cars 0.80 m/s2 from a stand,
  an Electroliner 0.60, falling away above the speed full effort is held to and to nothing at the balancing speed, 68
  to 82 mph by the length of the train and 85), runs at no more than the level speed that fills the time its timetable
  gives, and brakes at 0.9 m/s2 (the rate it already stopped for a signal at) for each lower figure ahead and for the
  stop. A higher figure for under 120 m between two lower ones is not run up to. Where the time cannot be kept it runs
  as fast as the restrictions and its cars allow, arrives late, stands a quarter of a minute (or what the timetable
  gave, if less), leaves late by that, and makes the time up where a later run has time in hand. Its place still
  follows from the clock alone, so a run can begin at any hour as before. Running ahead of the player's train to a
  passing track, and coming out of one, it keeps the same restrictions and 15 mph through the turnouts, and it now
  starts from a stand there (it had left a passing track at once at its timetable's speed).
- *The branch trains* the same way along their courses, at their own figures (0.55 and 0.7 m/s2, 45 mph).
The balancing speed is new to the timetable's trains: placed by the clock they had none (a two-car local was made to
average 84 mph from Deerpath to Sheridan Elms, start to stop).

**The audit, after.** The same two runs and the five others of the keep-clear re-check below (21 hours in all, both
lines, with and without the player's train): in every one, for every kind of train, no time over and no place over; the
worst anywhere 0.2 mph. `build/shot` with `LIMITS=1` lists the player's train's own restrictions along both lines exactly as the version
before did, to the byte: nothing of the player's was changed.

**The timetable.** `TTFIT=3 build/shot` runs every train of the timetable alone against the restrictions
(`TTFIT_FREE=1`: against none, which shows what the cars themselves cannot do).
- *The Loop.* The public timetable gives a minute from each Loop station to the next. At 15 mph round the Loop that
  cannot be kept: Randolph and Wabash to Clark and Lake loses 34 s (475 m and the curve at Lake and Wabash), Clark and
  Lake to the Merchandise Mart 37 s (Tower 18's curve), the others 5 to 18 s each. A northbound train leaves Chicago
  Avenue 90 s late (an Electroliner 100 s: it is 92 s late at Belmont, 43 s at Wilson Avenue) and is on time from
  Howard Street; a southbound one is latest at LaSalle and Van Buren, 32 to 72 s, and on time at Roosevelt Road. Of a
  limited's 90 s about 17 are the cars' own, of an Electroliner's 100 about 28 (it cannot make the 590 m from Clark and
  Lake to the Merchandise Mart from a stand to a stand in 45 s with no restriction at all). Tried and put back: with 20
  mph on the Loop's straights an Electroliner's 100 s is about 75, with 25 mph about 68; it is the curves, and a
  timetable that counts minutes. The figure is the line's own and the player's train is held to it,
  so it was left; see "for the owner" below.
- *North of Howard Street* the restrictions cost: Edison Court to Zion 35 s (its 10 mph of December 1950 from a
  stand; 11 s of it the cars' own), and under a minute on a few long runs through South Upton and North Chicago
  Junction (Dempster Street to Lake Bluff 39 s, Glenayre to Lake Bluff 57 s, Downey's to Dempster Street 52 s).
- *What no train could do.* The timetable's flag stops stand two minutes apart whatever the distance: Deerpath to
  Sheridan Elms southbound (3.4 km, 52 s lost), Downey's to Lake Bluff (41 s), Northbrook to Woodridge (30 s),
  Northfield to Northbrook (28 s), and so up the Skokie Valley; No. 402 is given five minutes from Lake Bluff to
  Highmoor, 10.6 km (87 s lost by the cars alone, 194 s with the 30 mph from Lake Bluff to South Upton). With no
  restriction anywhere 40 trains of 193 are over 15 s late somewhere and 7 over a minute; the ten that end their run
  over half a minute late do so with or without the restrictions (No. 701, by 112 s; Nos. 709, 733, 707 and 705).
- *In all,* with the restrictions: 145 of the main line's 193 trains are over 15 s late somewhere (66 over a minute),
  nearly all of them in the Loop and back on time by Howard Street or Roosevelt Road; the latest anywhere No. 402,
  237 s at Highmoor. On the Evanston line all 144 pass through the Loop: latest 96 s, none late at the end of its run.
- *The branch trains.* Their times between stops were made by the generator as the least their three figures allow
  with no restriction, so each restriction makes them late by what it costs: a Shore Line local northbound 26 s at
  North Chicago Junction and 36 s from there to Tenth Street (35 s southbound at Lake Bluff); a Mundelein train 35 s at
  Knollwood or Deerpath; the Lake Bluff car 45 s. The cure is in `tools/nsl_branches.py` (the time it allows, or a
  speed above 20 m/s for cars that balanced at 68), which was not run.

**The CTA's running.** The same service takes about a twelfth more train-hours in motion on the courses (75.7 to 81.8
in the morning's three hours; on their own tracks 24.4 to 28.3), three more trains are out at the end (58 of the 72),
and the Ravenswood now takes Clark junction at 15 mph: with its 91 m behind it, 40 s from its waiting place to clear
of the southbound track where it took about 27.

**Keeping clear, measured again** (the section above; the same runs, on the tree with the work branch of 22 December
merged; the player's train at 15 m/s). In each cell the figure then, and now.

| line, hours, player's train | nearest | CTA held for a North Shore train | longest CTA stand, any cause | North Shore held | North Shore late for holds | brought up short |
|---|---|---|---|---|---|---|
| main, weekday 6-9, none | 2.76; 2.75 m | 44, 35 s; 57, 35 s | 84; 67 s | 1, 25 s; 7, 10 s | 4 s, 43 s; 7 s, 41 s | 0; one train, two steps |
| main, weekday 16-19, driving | 2.81; 3.03 m | 65, 51 s; 47, 39 s | 75; 74 s | 10, 54 s; 6, 53 s | 2 s, 43 s; 3 s, 69 s | 0; 0 |
| main, Sunday 21-24, none | 3.09; 3.07 m | 15, 33 s; 9, 22 s | 55; 77 s | 0; 2, 4 s | 1 s, 6 s; 2 s, 14 s | 0; 0 |
| Evanston, weekday 6-9, none | 2.75; 2.94 m | 59, 37 s; 59, 36 s | 76; 77 s | 1, 22 s; 6, 13 s | 4 s, 43 s; 9 s, 50 s | 0; 0 |
| Evanston, weekday 16-19, none | 3.03; 3.04 m | 62, 47 s; 42, 29 s | 75; 77 s | 1, 0 s; 2, 44 s | 4 s, 53 s; 7 s, 67 s | 0; one train, one step |
| Evanston, weekday 6-9, driving | 2.75; 2.93 m | 43, 37 s; 50, 86 s | 76; 87 s | 1, 6 s; 8, 114 s | 2 s, 11 s; 4 s, 23 s | 0; 0 |
| Evanston, Sunday 21-24, driving | 3.07; 3.05 m | 17, 33 s; 7, 28 s | 53; 77 s | 2, 8 s; 3, 4 s | 3 s, 31 s; 3 s, 21 s | 0; 0 |

Nothing came within a car's width (2.7 m) in any run; no train of either family stood four minutes; none was standing
at the end. None of that work's rules was changed. Two things are new, both at Clark junction and both of the 15 mph:
- *A North Shore train waiting behind a Ravenswood train.* In the Evanston line's morning with the player's train
  driving, No. 707 (run ahead of the player's train, off its timetable) stood 114 s behind a Ravenswood train that stood
  two minutes at its waiting place short of the junction: two southbound North Shore trains went by, then North-South
  trains, and it needs 40 s of clear road across three tracks where it needed 27. An Evanston Express stood 86 s behind
  No. 707, and the player's train behind that. The waits end of themselves (a minute and a half for the CTA's own
  trains, half a minute for a North Shore train), as that work arranged. The real junction was just such a place.
- *Brought up short,* twice in the seven runs (speed taken off at 3 to 4 m/s2 for a tenth or two of a second, then its
  ordinary braking): a southbound North Shore train already braking for a Ravenswood train on the crossing when a
  second, coming off the branch, came within its 230 m and took the junction too; that train's waiting place is where
  its corner is already in the way of the southbound track, so it says it will be there. Not changed: it is that work's
  rule. A cure would be for a train that means to wait to wait short of that point.

**Found on the way; for the owner.**
- *The Loop's corners at 10 mph.* The one figure found for the Loop: "A speed board further restricts speed to 10 mph on
  the curve" at Wabash and Lake, and "the equilibrium speed for the 89.77-ft radius curve is 10 mph" (National
  Transportation Safety Board, NTSB-RAR-77-10, pp. 13 and 29, the collision of 4 February 1977). Of 1977, not 1950; the curve is the
  same. The line's table has 15 round the Loop for the player's train and so for every other. If the corners are to be
  10, it is one row for all trains and the player's alike.
- *The Wells Street bridge.* A drawbridge on the line's own tracks with no restriction for the player's train, so none
  for the others (the other lines' three drawbridges have an ASSUMED 15). A 15 there costs a North Shore train about
  15 s more each way, where it is already losing time.
- *The Loop's 15 against the timetable* (above): every North Shore train is a minute to a minute and three quarters
  late through the Loop by it, and the player's train driven to the limit as much. (Decided the same day for the
  computer's North Shore trains: "Keeping time through the Loop", below.)
- *The player's train* is shown no figure for the turnouts of a passing track it is ordered into, nor for the
  crossover at the Milwaukee terminal beyond the street's 25 and the terminal's 10. Not changed.
- *The timetable's data:* No. 402's five minutes from Lake Bluff to Highmoor (10.6 km) looks like a slip in
  `data/timetable_1949.json` or in the stops it is matched to.
- *A train leaving its timetable to run ahead of the player's* moved that step's distance twice (a jump of under a
  metre, once): put right for the trains run by the restrictions.

**Keeping time through the Loop (the owner's choice, 22 December 2026).** Asked whether the computer's North Shore
trains should hold the Loop's 15 mph and run late or keep their timetable, the owner: "Keep time in Loop". So, for the
North Shore's trains of the timetable only, on the runs from stop to stop between Roosevelt Road and Chicago Avenue,
both ways and on both lines (`TIME_KEPT`, `src/limits.cpp`; `fit_lift`, `src/nsl.cpp`): where a run cannot be made in
its time at the restrictions, they are raised for that run by the smallest common factor that makes it fit, no figure
being taken above the 'L''s general 35 mph for these trains there. The whole-train rule and the braking ahead are as
they were: the train still slows for each curve, in proportion, and holds the figure until its last car is clear; it is
driven harder. A run that fits at the posted figures is not touched, and one that cannot be made with every figure at
35 is as late as that leaves it. Everywhere else these trains keep the restrictions as before; every CTA train and
every branch train keeps them everywhere; a North Shore train run ahead of the player's train, off its timetable, keeps
the posted figures; the player's train is shown what it was. The factor of each run is kept beside the train's times
(`TT_LIFT`) and is listed by `TTFIT`, which now gives the lateness at the posted figures and with the factors.

| run (main line) | given, with the stand | factor: local of 2, limited of 3, limited of 5; Electroliner | most made | lost at the posted figures; now |
|---|---|---|---|---|
| Roosevelt Road to Adams and Wabash, 1,410 m | 240 s | 1.00 | | 0; 0 |
| Adams to Madison and Wabash, 185 m | 60 s | 1.00 | | 0; 0 |
| Madison to Randolph and Wabash, 295 m | 60 s | 1.26; 1.36 | 19, 20 mph | 7 s; 0 |
| Randolph and Wabash to Clark and Lake, 475 m | 60 s | 2.33, every figure at 35 | 35 | 34 s; 4 s |
| Clark and Lake to the Merchandise Mart, 590 m | 60 s | 2.33 | 35 | 30 s; 9 s |
| Merchandise Mart to Grand Avenue, 355 m | 60 s | 1.75 (its lowest figure is 20) | 35 | 5 s; 0 |
| Grand Avenue to Chicago Avenue, 515 m | 60 s | 1.00 (a limited of five 1.17): the figures there are 35 already | 35 | 5 s; 5 s |
| Chicago Avenue to Grand Avenue, 515 m | 60 s | 1.00 (a limited of five 1.17) | 35 | 6 s; 6 s |
| Grand Avenue to the Merchandise Mart, 355 m | 60 s | 1.75 | 35 | 5 s; 0 |
| Merchandise Mart to Randolph and Wells, 475 m | 120 s (an express has more) | 2.33 | 35 | 7 s; 2 s |
| Randolph to Madison and Wells, 255 m | 60 s | 1.39; 2.33 | 21, 30 | 1 s; 0 |
| Madison and Wells to Quincy and Wells, 360 m | 60 s | 1.71; 2.33 | 26, 35 | 17 s; 0 |
| Quincy and Wells to LaSalle and Van Buren, 345 m | 60 s | 1.59; 2.33 | 24, 35 | 15 s; 0 |
| LaSalle and Van Buren to Dearborn-State-Van Buren, 260 m | 120 s | 1.00 | | 0; 0 |
| Dearborn-State-Van Buren to Roosevelt Road, 1,260 m | 180 s | 1.00 | | 0; 0 |

The largest factor is 2.33 (35 over the Loop's 15), on the two runs through the corners at Lake and Wabash and at
Tower 18 and southbound from the Merchandise Mart; the most any train makes on a raised run is 35 mph. Northbound trains
left Chicago Avenue 71 s late on average and 100 s at most at the posted figures; now 15 s on average and 31 s at most
(an Electroliner), the latest at any of these stops. Southbound they are on time at Roosevelt Road as before, and the
latest at any Loop stop is 16 s where it was 72. What is left is what the cars cannot do in the timetable's minute with
every figure at 35: 4 s from Randolph to Clark and Lake, 9 s on to the Merchandise Mart, and 5 s from Grand to Chicago
Avenue, where no figure is under 35 to raise. On the Evanston line the same runs (its Merchandise Mart stop stands 80 m
further north); of the trains out in its morning the latest left a stop of them 31 s late northbound, 6 s southbound.

Keeping clear, with these trains now through Tower 18, Tower 8 and Clark junction faster than the CTA's (a weekday, 6
to 9, the player's train driving): on the main line the nearest 2.75 m, none under 2.7; CTA trains stood for a North
Shore train 43 times, 37 s at most, and 92 s at most for any cause; North Shore trains stood for a CTA train 9 times,
110 s at most (No. 801 behind the trains waiting at Clark junction), none brought up short, late for holds 6 s on
average and 67 s at most. On the Evanston line 2.93 m; 50 times, 86 s, and 87 s; 11 times, 114 s at most, none brought
up short, 7 s on average and 83 s at most. No train of either family stood four minutes and none was standing at the
end; in both runs no train of any kind was over its figures (these trains being measured against theirs as raised).
A North Shore train now overtakes nothing in the Loop but comes up behind the CTA's trains sooner, since they keep 15:
it is held more often there (9 and 11 holds where the same Evanston morning had 8), and what it loses so it does not
make up, as before.

**Tools.** `tools/shot.cpp`: in `TRAINS`, the speed audit (`AUDIT=n` lists the n worst places of each kind,
`OLDLIMITS=1` runs the trains as up to 0.2.64); `LIMITTABLE=1`; `TTFIT=3` (or 5: limiteds of five cars), `TTFIT_FREE=1`,
`TTFIT_TRAINS=1`; `TTTRACE=number` (one train of the timetable second by second, now and as it was placed before).

**Not done, or not known.**
- No rule book of about 1950 for the 'L' and none for the North Shore's branches: the junction, crossover, pocket and
  drawbridge figures are all 15 by assumption, the general figures 45 and 25.
- The CTA's trains between two restrictions close together get up a few miles an hour and brake again; the North
  Shore's do not.
- The branch trains' lateness (above) waits for the generator. A Mundelein train that hands over to a train of the
  timetable at Deerpath arrives 35 s after that train's time.
- The trains of the timetable still do not see one another, as before.

**Checks.** No tests were run (they wait for the publish) and the web module was not built; the four sources
changed for the trains compile for the browser with no call it does not have. Nothing generated was changed. Expected
of the tests: none steps these trains and asserts where one is; the branch trains' test (no train moves more than 24 m
in a second) holds, their most being 20.

## Stray high-tension towers north of Northbrook, and an audit of every tower's spacing (not yet published)

Asked: "north of northbrook there is a strange cluster of high tension towers that shouldnt be there".

- **What it was.** From 29.27 to 29.40 mi (a third to half a mile north of Northbrook station) the scene had nine towers of
  the second tower line where two stand: two in the middle of a span 7 m from each other, one of them doubled; two 18 m
  either side of the line's tower at 29.36 mi, one doubled; and one 71 m west of the track with the wires of two spans
  crossing the catenary to it and back. Today's map (OpenStreetMap) draws a junction there: the 138 kV line's two
  circuits are each led by a way of their own (ways 486833274 and 486833275, six nodes and 275 and 300 m each) off the
  line's towers, over poles set in the span and beside the tower, across the old roadbed to a tower west of it, from
  where a line (way 486833276) runs west along the road at 42.1452 N, mapped for 3.7 km. The builder took every node of
  a way for a tower. The line to the west was itself never drawn (both short ways end on its first tower, so the
  builder took them as meeting each other and followed nothing on), which left its first tower standing alone across
  the track with a loop of wire to it.
- **The same fault elsewhere, by the audit below:** at 28.0 mi, where the line passes today's Northbrook substation
  (three short ways along the line and two side by side between the same two towers: eight supports in 520 m where
  four towers stand, two of them doubled); at 20.5 to 20.6 mi, where the line from the Niles Center yard and the line
  from the south-west meet (six poles of three short ways, one doubled, two spans across the track to a pole east of
  it, and wires ending in the air); one pole beside a tower at 24.21 mi, one in a span at 19.63 mi, one at 79.99 mi.
  And on the lines' own long ways: pairs of supports 13 to 19 m apart where one tower stood (30.02, 30.12, 31.23 and
  38.84 mi), two more on the canal line 15 and 38 m from the next and one at 25.08 mi 27 m from the next, a support 45
  to 49 m beyond a tower with the rest of the span after it (21.97, 36.08 and 41.61 mi), a node drawn twice 1 to 2 m
  apart (81.98, 83.78, 84.10 mi) and one way that names a node twice (81.86 mi). Seven towers in all were doubled (a
  second tower set on the first, to carry a second way's wires).
- **What stood there about 1950.** The State's air photograph of 1938-39 over the place (Illinois State Geological
  Survey, Cook County, 0.59 m to the pixel, `cook1938`) shows the North Shore's two tracks with the catenary bridges as
  dark ticks across them every 76 to 90 m, the right of way's east fence about 30 m east of the east track, a farm road
  crossing all the tracks on the level at 29.37 mi, a farmstead with its drive exactly where the tower west of the track
  stands today, and the road to the west lined with trees along a golf course: no substation, no switching structure, no
  line of towers leaving to the west. The lattice towers themselves cannot be made out on it there (the frame is soft;
  further south, at 27.9 mi, the same survey is sharper and shows the bridges and bare trees' shadows, but no tower
  that can be told from them), so the count of tower lines rests on what the earlier notes have: the company's
  cross-section (two tower lines east of the tracks, 60 ft 6 in apart) and Railway Signaling of June 1938 (three
  132,000 volt lines beside the tracks: three circuits, for which two lines of double-circuit towers suffice). The Lake
  County photograph of 1961 at 30.0 mi shows what reads as a tower's shadow beside each of the strip's two towers there,
  a span apart; the second line's cannot be told on it. At 28.0 mi the 1938-39 photograph shows fields and a
  farmstead where today's Northbrook substation lies. So in 1950 the two lines ran straight through all three places
  (ASSUMED for the junction at 20.5 mi, below). Looked for and not found in the time given: when the Northbrook
  substation and the line to the west were built.
- **The rule** (`tools/build_scene.py`, "a junction's own supports are not the line's towers"; the drawn substations
  and everything within 150 m of their fences are left to `tools/power_yards.py` exactly as they were):
  1. A way under 600 m that touches no drawn substation is a junction's work, not a line. Its own supports are not
     towers; one standing within 13.7 m of a tower of a line counts as that tower.
  2. The line is carried through: between two line towers that a junction's ways join, by the shortest way, a tower
     stands at each even division at about 500 ft, on the junction's support nearest the division; the other supports
     go. Supports that lead to no second line tower (a tap to a line not drawn) go with their wires.
  3. On a line's own way no two towers stand under 60 m apart (the strip's own rule): of two that do, the one whose
     going leaves the more even spans is left out and the wires carried over. A tower in the middle of one standard
     span (its two spans together no more than 1.1 spans, 168 m) has been set in the span since and is left out too.
  4. No tower is doubled: where a span joins two towers that both lead on already, the shorter chain of towers is
     turned round to end there (a tower leads on to one next only). A span that would close a ring is not made.
  5. A tower of another line stands no nearer the strip's tower line than 13.7 m: one that does is set out square from
     the track to that distance. Where the map itself leaves a gap of more than 1.5 spans between two towers of a line
     within 70 m of the track, ASSUMED towers (flag 2) stand at the even divisions.
- **How near two towers can stand.** Both forms (27.8 m and 32.3 m) have the same arms: the middle arm reaches
  14 ft 11 in from the tower's middle, and a tower keeps 15 ft between one conductor and the next above it. Two towers
  whose facing arms keep that same 15 ft apart stand 2 x 14 ft 11 in + 15 ft = 44 ft 10 in, 13.7 m, middle to middle:
  ESTIMATED as the least, for either form and for one of each. The drawing itself has its two lines 60 ft 6 in
  (18.4 m) apart, each tower taken in the middle of its strip.
- **What the rule does at each place.** North of Northbrook: the seven stray towers go, the line's towers at 29.27
  and 29.36 mi are joined by one span of 152 m, and the tower set in the span at 29.51 mi (82 m and 84 m) goes.
  At 28.0 mi the line runs 27.81, 27.93, 28.03, 28.13 mi (spans of 194, 163 and 163 m) on four of today's supports,
  four others and two doubles gone. At 20.5 mi the line from the Niles Center yard, whose wires ended on a pole 13 m
  from the other line's tower, is joined to that tower by a span of 107 m (as today's wires run; that the two lines
  met there in 1950 is ASSUMED), and the poles and the spans across the track go. At 39.2 mi the short way's two
  supports stand a span apart and stay, as does one at 79.2 mi. The other towers set in a span that go: 24.91, 25.07,
  32.79 and 34.55 mi, and one 2.7 km from the track at 79.22 mi. At 34.41 mi one ASSUMED tower fills a gap of 300 m in
  the map. Six towers are set out from the strip's line: 4.0 m at 32.55 mi, 4.4 m at 36.62 mi, 1.2 m at 32.46 and
  38.94 mi, under 0.3 m at 32.37 and 36.70 mi.
- **The audit, by figures** (`python3 tools/tower_audit.py`, on the scene's tower list; miles along the line):

  | | published list | with the rule |
  |---|---|---|
  | towers (the map's lines, the strip's, gantries) | 923 (656, 255, 12) | 880 (613, 255, 12) |
  | spans | 914 | 873 |
  | two towers at one place | 7 | 0 |
  | two towers within 13.7 m | 14 | 0 |
  | a span under 60 m between two towers | 22 | 0 |
  | a line's last tower with its wires ending in the air | 14 | 0 |
  | 200 m sections with more than 4 towers within 100 m of the track | 10 | 0 |
  | spans across our track | 10 | 6 |
  | towers where three spans or more meet | 9 | 2 |
  | pairs 13.7 to 18.4 m apart | 35 | 30 |
  | spans over 229 m: the map's lines; the strip | 16; 12 | 15; 12 |
  | spans under 60 m to a yard's gantry | 3 | 3 |

  The ten crowded sections were at 20.51, 24.11, 24.85, 25.10, 27.96, 29.20, 29.33, 29.45, 31.19 and 36.04 mi.
- **What is left, and is true.** The 30 pairs 13.7 to 18.4 m apart are 29 places where today's second line stands
  nearer the strip's line than the drawing has it (22.9 to 38.9 mi) and one pair of two parallel lines' towers by the
  Oak Creek plant, 2.8 km from the track. The six spans across the track are where a line crosses it on today's map: 19.08 mi (the
  line beside the Niles Center branch), 20.60 mi (the second line coming over to the strip), 38.94 mi (the second
  line leaving at South Upton, 289 m because its tower on the roadbed is left out), 74.61, 78.94 and 81.86 mi. The two
  towers with three spans are the tower tapped by Elmwood's gantry (24.67 mi) and the meeting of the two lines at
  20.53 mi. The long spans of the map's lines are all on today's map and 0.3 to 4 km from the track but the one at
  38.94 mi; the strip's twelve are where no tower could stand (0.2.34). The strip's four last towers are its two ends
  and the gap at the Lake Bluff curve. No span runs from the strip's towers to another line's.
- **What changed and what did not.** 43 towers fewer: the 7 doubles, 18 poles of the junctions, 13 second supports and
  6 towers set in a span gone, one ASSUMED tower new; 6 moved (and the tower at 81.86 mi stands on its node's second
  drawing, 0.9 m off). The strip's 255 towers, the 12 gantries, the ten yards,
  the railway's eight substations and the buildings and trees kept out of the yards are exactly as they were; 73
  towers lead on to another neighbour than before (four chains turned round, and the neighbours of those gone). The
  regenerated scene of the main line differs from the published one in the rows of its tower list and their count
  and in nothing else; the Evanston line has no towers. The builder's tower code, cut out and run alone on the map,
  gave the published list tower for tower before the change, and the list the one scene build then wrote after it.
- **The builder prints** (to check a build against): before, `high-tension lines: 34 ways beside the track, 14 followed
  on from their ends; 698 towers, 685 spans (7 doubled at a junction); ends: 25 at a substation, 0 loose` and `the
  substations' own structures: 923 towers were 953, 12 of them take-off gantries; 10 yards were 12`. Now `... 654
  towers, 643 spans; ...`, `junctions: 16 short ways clear of the drawn yards, carried through on 14 spans; of their 20
  supports 5 stand; towers of a line left out: 14 nearer than 60 m to the next, 6 set in the middle of one span; 4
  chains of towers turned round, 0 rings not closed`, `the lines beside the strip: 6 towers set out to 13.7 m from its
  tower line; the map's gaps beside the track: 1 ASSUMED towers (0 places not clear)`, `the substations' own
  structures: 880 towers were 910, ...`, `towers: 880`; the strip's line (168 and 87 ASSUMED) and each yard's line as
  before. (The count of spans no longer counts a span that two ways share twice.)
- **ASSUMED and ESTIMATED.** That the towers of today's map which the rule keeps stood in 1950 (as before). That a
  support in the middle of one standard span, and the second of two supports under 60 m apart, have come since. The
  place of the tower at 34.41 mi. The five supports that stand in for towers at 28.0, 39.2 and 79.2 mi (today's, at
  the places an even division asks for). The least distance of 13.7 m.
- **Seen and not changed.** The line that today leaves westward at 29.4 mi is not drawn, nor today's Northbrook
  substation at 28.0 mi (the map extract has no outline for it). The first tower line (the strip's) still begins at
  Dempster Street, so the line from the Niles Center yard, which may be its southern end, stops at the meeting at
  20.5 mi. A tower of the line from the south-west stands on a street of today's map near 20.4 mi (the map's lines are
  not tested against streets). Both period photographs show the roadbed about 8 m east of the model's track at 29 to
  30 mi; whether that is the mosaics' fit or the line's was not looked into. The wire clearances noted near 42.04 and
  42.72 mi are not touched: the nearest tower changed is one 2.2 km west of the track at 41.61 mi.
- **Checked** with one scene build of the main line, the audit, and renders from the cab northbound at 29.23 and
  29.29 mi and from above, before and after, with one each at 20.5 and 27.8 mi after. Not run here: the tests, the web
  build, the Evanston line's scene build.
