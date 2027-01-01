# The buildings of the kit: a landmark written down as a file

Most of the landmarks along the line have a model of their own in C++ (`src/skyline.cpp` and its neighbours). Since the end of December 2026 a building can instead be *written down*: one file, `data/kit/<slug>.json`,
that says what was measured and counted (its blocks, its storeys, the windows in each bay, its cornices, signs and tanks), and one drawing kit (`src/kit.cpp`) that builds every such file. Nothing in a file is code.
A file rests on sources, which it names, and says which of its figures were measured, which estimated and which ASSUMED.

**To add or change a building**
1. Write or edit `data/kit/<slug>.json`. `python3 tools/kit_elev.py data/kit/<slug>.json` checks it and draws its plan and its fronts flat, on a metre grid: lay them beside the photographs. `python3 tools/kit_view.py
   data/kit/<slug>.json out.png` draws it standing, by the game's own renderer.
2. `python3 tools/landmark_ground.py` (the ground under it), `python3 tools/build_kit.py` (`src/gen/kit.cpp`), `python3 tools/build_skyline.py` (its landmark), `python3 tools/build_placards.py` (its name board).
3. The scene (`tools/build_scenes.py`: every line's at once) has to be built again before a version goes out: whatever of today's streets, buildings, trees and car parks lies in the building's ground plan is left out there.

**How it is drawn.** Three forms are made from one file: far (its blocks with their windows as marks in one face), near (within 4.5 km: every storey's windows, cornices, tanks and signs in few triangles) and close (within
about 250 m: windows with frames and depth, piers, fire escapes, railings). The near form is what stands for most of the time, so it is kept light; a close form is made when one comes near and dropped behind. The rest is as for
any landmark (docs/DATA.md): it stands on the ground of its place, keeps clear of the tracks, sinks behind the real horizon and lights its windows after dark by what is behind them (`glass`).

## Frame
Metres. The plan has its own axes: `x` to its east, `z` to its south, from the point `lat`, `lon`. `turn` = how many degrees the plan's east points NORTH of true east (the Loop's street grid: about 1.1; a
north-south street that runs exactly true: 0). Heights `y` are over the sidewalk at the main front. A corner is `[x, z]` or, straight from today's map, a latitude and a longitude: `"ll": [[lat, lon], ...]`
in place of `"poly"`.

## The file
```
{
 "slug": "example_block", "class": "detailed",               // or "stand-in"
 "name": "Example Block",                                    // as it was known in 1950 (its name board in the game)
 "name_today": "...", "address": "...",
 "lat": 41.88, "lon": -87.62, "turn": 1.1, "coord_basis": "OpenStreetMap way 1234, today's outline",
 "year": 1912, "demolished": null, "storeys": 16, "height_m": 64.0,
 "colours": {"brick": [0.52,0.29,0.22], "terra": [0.86,0.84,0.77], "granite": [0.52,0.50,0.48]},   // red, green, blue 0..1, as it looked in 1950 (soot)
 "masses": [ ... ], "things": [ ... ],
 "description": "two or three plain sentences: material, shape, what one knows it by, state in 1950",
 "sources": ["link (what it gave)", ...], "measured": ["..."], "estimated": ["..."], "assumed": ["..."],
 "since_1950": "what stands there now that did not then, and is left out",
 "seen": "which fronts the train sees, from where",
 "special": ["anything important the format cannot say, in words and numbers"]
}
```

## Masses: upright blocks, each with its own walls and roof
```
{"id": "tower", "rect": [x0, z0, x1, z1],                    // west, north, east, south; or "poly": [[x,z],...] round any outline, light courts included; or "ll"
 "y0": 0, "y1": 64.0,                                         // its walls' foot and head, the parapet included
 "wall": "brick",                                             // a colour's name (or [r,g,b])
 "roof": {"kind": "flat"},                                    // see below
 "cornice": {"h": 1.6, "out": 1.2, "col": "terra"},           // the moulding at its head, if it had one in 1950 (many were cut off later, some before)
 "faces": {"E": [bands], "S": "=E", "N": [bands], "*": [bands]} }
```
Setbacks, towers, penthouses, wings: one mass each, standing on or against the others (they may touch or overlap a little; two walls must never lie in the same plane one over the other: let the upper mass stand back 0.1 m).
**Faces**: for a rectangle `N E S W`; for an outline the number of the edge ("0" = from corner 0 to corner 1) or `N E S W` for every edge that looks that way; `*` = all the rest; `"=E"` = the same as E.
The street fronts and what the train sees must be counted; a back or a court wall may be put in by rule (say so under `assumed`).

## Bands: a face from the ground up
Each band is a run of storeys that look alike. They stack from the mass's foot; what is left up to `y1` is plain wall.
```
{"n": 11, "h": 3.75,                                          // 11 storeys of 3.75 m
 "row": [{"bays":1,"win":2}, {"bays":7,"win":3,"w":1.15,"gap":0.2}, {"wall":2.0}, {"bays":1,"win":2}],
 "sill": 0.9, "head": 3.0,                                    // the glass, over each storey's floor
 "arch": "flat",                                              // "round", "segment", "pointed": of the band's top storey if "top_arch": true, else of every storey
 "rec": 0.25,                                                 // how deep the glass sits behind the wall's face
 "wall": "brick", "span": "terra",                            // the piers; and the spandrels between one window and the next above (left out: as the wall)
 "piers": {"out": 0.25, "col": "terra", "shape": "flat"},     // piers or half-columns ("round") standing out from the wall on the bay lines, the band's whole height (left out: none)
 "glass": "office",                                           // "office", "hotel", "flat", "loft", "shop", "store" (a department store's floors), "hall" (one great room lit as one), "church", "dark"
 "course": {"h": 0.6, "out": 0.35, "col": "terra"},           // a moulding at the band's head
 "out": 0.0}                                                  // the whole band stands out (+) or back (-) from the mass's face
```
`"kind"`: left out = windows; `"shops"` = a street front of display windows (its `row` gives the bays; `"door": [2]` numbers the bays, from 0, that are entrances; the band's `wall` the piers); `"blank"` = plain wall;
`"louvre"`; `"garage"` (doors); `"open"` (an arcade or loggia one looks into); `"columns"` (a row of free columns on the bay lines, `"order"`: "plain", "doric", "ionic", "corinthian", the wall `"back"` metres behind).
**The row** runs from the left end to the right end as you stand in the street and look at the wall. `bays` = that many equal bays; they share out the length that is left, or say `"bay": 5.4` for their width.
`win` = windows in each bay (0 = a blank bay; `"C"` = a Chicago window: a wide fixed pane between two narrow sashes); `w` = a window's width, `gap` = the mullion between the windows of one bay; without `w` they fill the
bay but for a pier of `"pier"` metres (0.9). `{"wall": 2.0}` = two metres without windows.

**Oriels** (bay windows running up a front) on a mass: `"oriels": [{"face":"E","at":[4.2, 12.6],"w":3.2,"out":1.0,"y0":8.4,"y1":46.0,"form":"canted"}]`; `at` = their middles, metres from the face's left end; form
"canted", "round" or "square".

## Roofs
`"kind"`: `"flat"` (tar and gravel 1.0 m below the parapet's top; `"deck"` = its height if another), `"gable"`, `"hip"`, `"mansard"`, `"pyramid"`, `"cone"`, `"dome"`, `"barrel"` (bowstring truss), `"saw"` (saw-tooth: `"teeth"`: how many,
`"glass"`: "N" the side they look to), `"monitor"` (a raised glazed strip along the ridge: `"w"`, `"rise"`), `"shed"` (`"low"`: the side it falls to). `"top"` = the height of the ridge or crown over the sidewalk; `"ridge"`: "x" or
"z", the way the ridge runs; `"over"` = how far the eaves stand out; `"col"` = its colour (a gable's overhang runs up its two ends in the roof's own slope). Dormers: `"dormers": [{"face":"S","at":[...],"w":1.4,"h":1.8}]`.
A block that stands under the 'L' structure (the back rooms of the Uptown station) carries `"beneath": true`: the rule that keeps a building 3.6 m from the middle of a track (`tools/build_skyline.py`, `clear_of_tracks`) does not count it. That rule moved the whole station 19 m into Broadway before.
For a round-house or another ring: a mass with `"ring": {"at":[x,z],"r0":20,"r1":45,"from":30,"to":236,"n":28}` (degrees clockwise from the plan's north; n stalls) in place of `rect`, `y1` the outer wall's head, `"y1in"` the inner's.

## Things
Each `{"k": kind, ...}`. Those on a wall say `"on": ["mass id", "E"]` and `s` = metres from that wall's left end.
- `tank`: a roof tank on legs: x, z, y0 (the roof), legs (their height), d, h, col, text (painted round it twice, a '/' between two lines), letter (their height), reads (the side one reads it from: N, E, S, W; and the opposite one), board (the letters' colour). `stack`: a chimney: x, z, y0, y1, d0 (foot), d1 (top), col, square (true/false), text. Every real chimney
  smokes, and nothing else does (`tools/build_kit.py`, `smoke`): a works' chimneys (the works are listed there, `SMOKE_WORKS`) and the free-standing stack of a big boiler house (25 m and more, from the
  ground up) dark and thick; any other lightly, one of more than 1.35 m across as a large building's boiler (a little all the year), a smaller one as a stove or a fireplace (none in summer). A tank, a silo, a
  ventilator, a thin pipe and a turret drawn as a `stack` are told by their shape. `"smoke"`: "works", "power", "boiler", "house", "jack" (a roundhouse's) or "none" says otherwise, and is how a chimney drawn as a
  plain `box` says it is one. Of a house with many chimneys the widest smokes, and every third of the rest.
- `sign`: text, on + s (its middle) + y (the letters' foot), h (letter height), w (the whole line's length, where it was measured: the letters are set as wide as that), col, board (a colour, or none), lit ("no", "neon", "bulbs"), form: "wall", "roof" (letters on an open frame over the roof: give x, z, face
  instead of on), "blade" (a sign standing out from the wall, read downwards: y0, y1, out). Only what was there about 1950, and only firms' names that are the building's own.
- `clock`: on, s, y, d, lit, form "wall" or "bracket". `marquee`: on, s0, s1, y, h, out, col, text, lit. `canopy`: on, s0, s1, y, out, col.
- `arch` (a great entrance or window): on, s, w, y0, y1, form ("round", "pointed", "flat"), deep, col, fill ("door", "glass", "open", "dark"). `panel`: on, s0, s1, y0, y1, out, col. `columns`: on, s0, s1, n, d, y0, y1, out, order.
  `pediment`: on, s0, s1, y, h, out, col. `rail` (a balustrade): on, s0, s1, y, h, col. `escape` (a fire escape): on, s, w, y0, y1, step (floor height).
- `spire`, `dome`, `lantern`: x, z, y0, y1, d, sides (4, 8, 16), col; a lantern with `open`: seen through between its columns, that thick, a pier at each quarter. `urn`, `finial`, `statue`, `cross`, `flagpole`: x, z, y, h, col. `box`: rect, y0, y1, col (lift houses and the like).
- `bridge`: a covered way: from [x,z], to [x,z], y0, y1, w, col. `platform_canopy`: rect, y (eaves), rise, col, posts (how many).

A block that starts over the ground and does not stand on others all round (on columns, on legs, over a walk) is closed beneath by itself.

## Marks for the tools
- `"later": [ways]`: the numbers of today's buildings on the map (OpenStreetMap ways) that stand close by and were not there in 1950: the scene leaves them out (`tools/build_scene.py`, `LATER_WAYS`; any landmark's record may have it).
- `"part_of": "<slug>"`: a part of another landmark in a file of its own (a church's parish house): no name board.
- `"station": true`: one of the line's stations: the station's own board names it, and the plain house and canopy the game puts at a station without a model are left out.
- `"bells": 30`: there are bells in it, hanging so many metres up: they ring as a church's do.

## Churches
A church in detail has a file `data/churches/<slug>.json`, in the shape of an entry of `data/churches.json` (the first nine; the builder is `src/church.cpp`, the fields are explained at `struct SkyChurchModel` in
`src/skyline.h`): the body, the towers stage by stage, the windows, the colours, and under `"record"` what a landmark's record says (its place, its years, its sources). `tools/churches.py` reads both kinds. `"turn": 45` in a tower
stands it cornerwise; a porch is `{"kind": "screen"}` or `{"kind": "gabled"}`; `"dormers"` in the body is a row of them up each slope of the main roof: `n`, `u` (the first one's middle along the axis), `step`, `w`, `out` (how far their upright
faces stand from the axis), `sill`, `eave`, `top` (St. Patrick's, Milwaukee).

A water tower is a record of `data/water_towers.json`.
