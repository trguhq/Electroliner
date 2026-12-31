# Electroliner Simulator: 1950

A simulator of the North Shore Line (Chicago North Shore and Milwaukee Railroad)
Electroliner as it ran around 1950. The aim is the whole run, Chicago to Milwaukee,
88.9 miles, with the train and the lineside reconstructed from maps, drawings and
photographs.

The look is flat and smooth shaded polygons with vertex colour and alpha blending.
There are no textures: detail comes from geometry.

[Web version](https://electroliner.dev)

## State

You can drive the Electroliner from Roosevelt Road round the Loop and up the 'L' (steel
structure to north of Lawrence Avenue, then solid fill) to Howard Street, on to
Dempster Street (today's CTA Yellow Line) and along the abandoned right-of-way of the
Skokie Valley Route, by Lake Bluff, North Chicago Junction, Waukegan and Zion, through
Kenosha and Racine, and up South 5th and 6th Streets and over the 6th Street viaduct to the
Milwaukee terminal: 89.2 miles in all, on the real alignment and today's gradients,
through a guess at the country as it stood about 1950.

- Two trains to drive: the Electroliner, or a train of the standard steel coaches (700 series)
  on any limited, express or local of the timetable of 5 June 1949, stopping at the local
  stations too. The start screen lists the trains with their pictures, the timetable and the map.
- Other trains on a scheduled run: the CTA's 4000-series cars on the 'L' (at estimated
  intervals), and every North Shore train of the public timetable of 5 June 1949 over its part
  of the line (limiteds, expresses, locals, the Mundelein and Shore Line trains, and the other
  Electroliners); the block signals go red behind them.
- The skyline of the Loop: the twenty tallest buildings of 1950 as landmark models, seen
  in the distance from the 'L'.
- Inside the train: a seat in the coach and a view down the tavern-lounge to the bar
  (camera key), with free look by dragging with the right button in any view.
- Map during a run: M opens a map of the stretch between the stops either side of the
  train; the wheel zooms, dragging moves it.
- Start screen (version shown): pick the station to start from and the one to run to, in
  either direction, on a map of the whole line and then of the run chosen; pick any date
  from 9 February 1941 to 20 January 1963 and a time of day. The default is 9 a.m. on
  Tuesday 6 June 1950.
- Light and season: the sun is placed for the date and hour (daylight time as Chicago
  kept it); dusk, dawn, and a night sky with the 1000 brightest stars, the planets, and
  the moon in its true place and phase. After dark windows light up according to the
  hour, with station lamps, streetlights in built-up streets, yard lights on the larger
  shops and works, car headlamps and the train's headlight. Bare trees and snow in winter,
  new leaf in spring, colour in the fall.
- Bridges: mass-concrete abutments after 1920s practice, with breast walls and flared wing
  walls under the railway's bridges (built parallel to a street that passes on the slant)
  and breast walls with end posts where a street crosses the cut.
- Renderer: flat and smooth shading, z-buffer, blended pass, distance fog.
- World: track sections with their surroundings are built ahead of the train and
  released behind it; coarser ground reaches 1.2 km either side and 7 km ahead.
  Positions are double precision and drawn relative to the camera, ready for 143 km.
- Track: alignment from OpenStreetMap, heights from USGS 3DEP (see `docs/DATA.md`).
- Train: the four articulated sections, shaped from a side elevation and coloured
  from photographs; traction, braking, resistance and gradient. A cab view from the
  motorman's seat.
- Lineside: today's streets; buildings generated from footprints and kept only where
  county records date them to 1952 or earlier, each with a confidence rating and tags
  for what it rests on; ground that period air photographs show built up and today's
  map leaves empty is filled with tagged stand-ins (`docs/PHOTO_SURVEY.md`); grade
  crossings with flashing lights and gates that work, and street traffic that stops
  for them; street bridges over the cut; guessed stations, including the local
  stations closed in 1948; block signals; street trees; third rail, overhead wire
  and a pole line.

Not there yet: the rest of the line; bridges and stations as real structures;
other trains; curve superelevation; speed limits; sound.

## Build

Needs clang with the wasm32 target, wasm-ld, make and python3.

    make          # web/electroliner.wasm
    make test     # native headless tests, including a drive from end to end
    make shots    # render views to build/shots/*.png with the software backend
    make serve    # http://localhost:8080
    make route    # regenerate the route table (FETCH=1 downloads the sources again)
    python3 tools/build_scenes.py  # regenerate streets, buildings and crossings, every line's at once

Pushing to `main` publishes `web/` to GitHub Pages (`.github/workflows/pages.yml`);
the repository's Pages source must be set to "GitHub Actions".

Keys: `W`/`Up` power, `S`/`Down` brake, `Space` emergency brake, `C` camera, `B` fly the camera beside
the moving train (from any view but the cab; `W A S D`, `Q`/`E` and `Shift` then move it), `U` hide the
buildings that have no year on record (today's footprints kept only because their district was built up by
1950), `N` hide the reconstructed buildings (generic buildings of the period standing in for ones that are
gone), `R` restart. The page's own legend and its Help list them all.

## Layout

    src/            simulator, shared by the browser and native builds
    src/gen/        generated route table
    web/            browser host (WebGL 2) and the built .wasm
    lang/           the page's words and texts, a folder to a language (languages.txt lists them)
    tools/          route builder, PNG render tool
    tests/          native tests
    data/raw/       source data as downloaded
    docs/           data sources, reference notes, screenshots

The code is GPL-3.0. Map-derived data is under the ODbL; see `docs/DATA.md`.
