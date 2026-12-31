# The photo survey: every building checked against period air photographs (December 2026)

The scene's buildings come from today's map and the assessors' records. That leaves two kinds of
error: buildings kept on thin evidence, and buildings that stood about 1950 and are gone or are
simply not on today's map. This survey checks both against period air photographs over the whole
strip the scene draws (520 m each side of the line in Chicago, 840 m north of Howard Street).

Tools: `tools/air_photos.py` (fetch), `tools/photo_survey.py` (read the photographs),
`tools/build_photo_blocks.py` (fill empty ground), `tools/sanborn_racine.py` (Racine's 1933 map),
and the rules in `tools/build_scene.py`. The photographs themselves are in `build/air/` and are
not committed.

## What was looked at

| stretch | source | flown | ground per pixel | tiles |
|---|---|---|---|---|
| Chicago, Evanston, Skokie to the county line | Illinois State Geological Survey, `IL_Cook_1938_39` | 1938-39 | 0.67 m | 289 |
| Lake County, Illinois | the same survey, `IL_Lake_1946` (and `IL_Lake_1961`, read but not used for decisions) | 1946 | 0.61 m | 269 |
| Kenosha, from the line eastward, north to 42.588 N | `Kenosha_1937_Imagery` tile cache (ArcGIS Online) | 1937 | about 0.9 m | 28 |
| Racine, the city | Sanborn fire-insurance map of 1933, City of Racine GIS (`Sanborn/Sanborn_1933`) | 1933 | a map, not a photograph | 31 |
| Milwaukee County | Milwaukee County Land Information Office, `aerial_1951` | 1951 | 0.41 m | 166 |

All are rectified mosaics served over the web, so a point on the map is a known pixel. Every tile
is 800 Web-Mercator metres square at 1000 pixels (about 0.59 m of ground).

**Not covered:** Kenosha County west of the line and from 42.588 N to the Racine County line;
Racine County outside the 1933 map's sheets. The Wisconsin state photographs of 1937-41 exist only
as unrectified frames and were not used. South of Chicago Avenue the Loop and the South Side keep
their own earlier tools (rail yards traced by eye there), so the new fill does not run there.

## How the photographs are read

Nothing is labelled by eye. Two questions are learned for each source from the buildings the
records date: one dated before the photograph was a roof on it; one dated after it, on a block
where nearly every outline is later, was open ground.

1. **Is this outline a roof on the photograph?** From how the outline's inside contrasts with a
   ring about it, how strong the photograph's edges are along its sides, and how the ground looks
   at its middle; tried at shifts up to 9 m, since map and photograph differ by that much.
2. **Is this ground roofed?** From the ground's look on a 6 m grid (busyness, shadow, straight
   edges at right angles). Counter-examples are open ground then, main streets, our own track, and
   points inside cemeteries and parks: without the last, a summer photograph's tree crowns passed
   for roofs.

Tested on tiles held out of the training:

| source | outline: roofs found / open ground rejected (on plain blocks) | roofed ground: found / rejected |
|---|---|---|
| Cook 1938 | 93.1% / 93.4% | 86.6% / 88.0% |
| Lake 1946 | 98.7% / 98.1% | 80.5% / 96.1% |
| Lake 1961 | 96.8% / 98.0% | 88.2% / 92.9% |
| Kenosha 1937 | 87.5% / 86.8% | 75.1% / 81.3% |
| Milwaukee 1951 | 95.0% / 99.1% | 93.1% / 91.3% |

"Plain blocks" are those where nearly all dated outlines are older, or nearly all later, than the
photograph. Over all dated outlines the second figure falls (to 74% in Cook County), because a
building dated 1965 often replaced an older one whose roof is on the photograph.

## What changed in the scene

Buildings drawn: 87,575 before, **103,438** after. Of these 28,181 are reconstructions (tagged
`invented`; the `N` key hides them) and 457 are outlines from Racine's 1933 map.

**Existing buildings reviewed**

| verdict | buildings | what was done |
|---|---|---|
| no year on record, a roof of the outline is on the photograph | 1,087 | kept, tagged `air-photo` |
| no year on record, not on the photograph | 2,176 | dropped |
| no year, a building stands there on Racine's 1933 map | 20 | kept, tagged `period-map` |
| dated after 1950 by the record, yet a roof of this very outline is on the photograph | 2,213 | kept as a stand-in on today's outline |
| North Side lot rebuilt since 1950, roofed on the 1938 photograph | 272 | the earlier stand-in confirmed, tagged `air-photo` |
| North Side lot rebuilt since 1950, open ground on the 1938 photograph | 89 | the earlier stand-in dropped |
| dated before the photograph, not found on it | 1,014 | kept: the record stands. Not looked into further |
| dated 1950 or before, seen on the photograph | 16,158 | tagged `air-photo` as well as `record` |

In Milwaukee County the new reading replaces the first classifier of 1951 (95% and 99% right on
plain blocks, against 89% and 80%).

**Empty ground filled** (`data/reconstructed_survey.json`, 19,003 stand-ins)

| photograph | stand-ins | where they are |
|---|---|---|
| Cook 1938 | 7,126 | the North Side beside the 'L' (lots cleared since, alley garages and rear buildings), Evanston, Skokie |
| Lake 1946 | 6,257 | North Chicago, Waukegan, Zion: whole neighbourhoods today's map has no outlines for |
| Kenosha 1937 | 312 | east of the line |
| Milwaukee 1951 | 5,308 | the South Side's rear houses and lots off the freeway ground |

Lots are set along both sides of every street of today's map (also streets the scene had dropped
for want of buildings; with stand-ins along them they are drawn again), fitted into the gaps
between standing buildings, and built on where the roofed-ground map averages 0.70 over the lot
(0.78 on the 1938 photographs, 0.80 on Kenosha's; 0.88 where fewer than three dated buildings
stand within 150 m). A second pass takes roofed patches the lots did not reach and covers each
with rows of buildings of the neighbourhood's size (also in districts of Chicago cleared since,
where no dated building is left to copy: about the bend at 8.9 miles the reach is 1,000 m). The kind, width
and storeys of each stand-in are those of the dated buildings nearest.

**Racine.** The 1933 map colours every building by material. 3,063 lie within reach of the line.
For most a building kept from today's map already stands (a few lie on the tracks' margin and are
left out); **457 are added with the surveyors' own outlines**
(tags `period-map+outline-air-photo`, not `invented`). Their storeys are guessed from material
and size: the sheets give them in figures this tool does not read.

## How far to trust the fill

- **Self-test.** One dated building in ten was hidden and the tool run. Of the hidden buildings
  older than the photograph it set a stand-in within 15 m of 47% (Cook), 67% (Lake), 54% (Kenosha)
  and 66% (Milwaukee). The roof map itself finds 80%, 68%, 75% and 91% of them: the loss is in
  fitting lots, not in reading the photograph. Of sites known to have been open, a stand-in
  covered 0.8%, 0.2%, 0.7% and 0.1%.
- **By eye.** Random stand-ins were looked at over the photograph. Lake County, twelve: about
  ten on real houses. Cook County, twenty-four in two rounds, before its thresholds were raised:
  about eight and then nine of twelve right; the misses were slivers between buildings, a
  shadowed gap between apartment rows, a spot at a country crossroads, and a group on open ground
  beside a yard loop. Cook County was not sampled again after the thresholds were raised.
  Milwaukee and Kenosha were looked at as whole-area overlays, not sampled one by one.
- **What it cannot do.** A house is about ten pixels: the stand-ins give a block its right
  density and grain, not each building's true outline. Heights cannot be read from vertical
  photographs. The Illinois photographs of 1938 are twelve years early: ground built on between
  1939 and 1950 shows only through the records.
- **Large roofs.** Patches as big as a factory or school get no stand-in and are listed in
  `build/air/large_roofs.json` (35). Looked at by eye, most are the insides of house blocks, not
  single buildings; none has been traced yet.

## About the two bends of the 'L', and beyond them (31 December 2026)

The ground about the bends at North Avenue and Halsted Street, and the city the 'L' looks out over from them (`tools/view_ground.py`; docs/DATA.md, "The ground about the two bends"),
were gone over again. 85 tiles of the Cook County photograph were fetched for them, and 6,787 outlines of today's map judged by the readings learned before (`tools/photo_survey.py more`): nothing
is learned anew and no earlier verdict changes. `tools/build_photo_blocks.py west` sets the stand-ins, by its own rules, for the inner city defeats the trained reading: it finds a roof under
only 59 in a hundred of the outlines there that are older than the photograph.

- A lot counts as built on where the photograph is busy: the spread of brightness over 25 m, against the picture's own contrast over 200 m, since the frames there are of all degrees of haze.
- Each stand-in takes kind, storeys and size from one of the two dozen dated dwellings nearest, and not the usual one of them all.
- Lanes are found on the photograph and houses and sheds stand along them; rear houses stand within the blocks nearest the line.
- What is open ground on it (yards, playgrounds, a landmark's ground) was read off by eye and is kept open; so were the works and schools, which are traced (`data/near_north_1950.json`, `data/north_branch_1950.json`).
- **Self-test** (`west --holdout`): of 473 hidden buildings older than the photograph a stand-in comes back within 15 m of 78%, over the very spot of 58%; of the sites known to have been open then 5.0% are built on. That is more than elsewhere (0.8%): busy
  ground is taken for built-on ground.

## Ground-level and oblique photographs

Period photographs were looked at for five places, to check kinds and storeys.

| place | what the photographs show | verdict |
|---|---|---|
| Chicago, the Truman College block at Wilson and Racine | three-storey flat-roofed brick apartment buildings solid along a north-south street (Clifton Avenue ran through the block); one-storey shopfronts built out in front of three-storey flats on Wilson | kinds and storeys confirmed; buildings were mostly wider than the 25 ft lots set; Clifton Avenue is not restored |
| Chicago, Lake View by Wrigley Field | three-storey brick flats in an unbroken row backing on the 'L'; further off, flats alternate with 2 to 2.5 storey gabled frame houses; one-storey alley garages | partly: frame houses are under-represented |
| North Chicago, 16th to 18th Streets | detached one and 1.5 storey gabled frame houses, some brick; two-storey store buildings on State Street | confirmed; half the stand-in houses there are now one storey |
| Waukegan, Washington Street | one and 1.5 storey frame houses; the very large building on the 1946 photograph is Waukegan Township High School, which stands and is one of the scene's landmarks | confirmed |
| Milwaukee, South 5th and 6th Streets | two-storey frame duplexes 1.5 m apart, one-storey rear cottages on "A" addresses, three-storey brick store blocks on Mitchell Street and National Avenue | confirmed; a quarter of the stand-in houses are now one storey |

Photographs used: uptownupdate.com (CTA oblique of 25 June 1964; Wilson and Racine, 1955);
Library of Congress item 2024687346 ("Wrigley Field from air", 1951); thetrolleydodger.com
(the railway's negatives of 22 March 1934 at North Chicago, 16 December 1931 at Racine, January
1963 at Waukegan); the Illinois Digital Archives postcard collection (items 6052, 6294, 6557,
6623); Milwaukee Public Library historic photographs (items 6967, 7054, 9636, 9668, 9687, 9733);
University of Wisconsin digital collections (Kenosha obliques of about 1950-55). The Chicago
History Museum, UIC, the Chicago Public Library and the Tribune archive refused automated access
and are not covered. No oblique of Racine was found.

## Along the Ravenswood 'L' (31 December 2026)

The ground along the CTA's Ravenswood line (`tools/view_ground.py`; docs/DATA.md, "The city along the Ravenswood") has been asked about in the same way:
`python3 tools/photo_survey.py more cook1938 CANDIDATES.npz ravenswood` gives the verdicts for 17,203 outlines that had none (`build/air/scores/cook1938_ravenswood.csv`), by the two readings learned in the first
survey: of 12,452 that the records date before the photograph it finds 83.4 % on it; of 4,342 later ones it passes 59.8 % for a roof, for most replaced an older house; of 379 without a year 253 are on it and 58 are not.
`python3 tools/build_photo_blocks.py ravenswood LIST.json` fills the lots the photograph has roofed and nothing stands on. LIST.json has what stands and the streets; it must have today's garages too, which the far city leaves
out, or a cottage is set where each of them stands (3,580 stand-ins off the street lots without them, 1,246 with them). No stand-in is set in a park or a cemetery.
