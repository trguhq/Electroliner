# Electroliner

A simulator of the North Shore Line (Chicago North Shore and Milwaukee Railroad)
Electroliner as it ran around 1950. The aim is the whole run, Chicago to Milwaukee,
88.9 miles, with the train and the lineside reconstructed from maps, drawings and
photographs.

The look is flat and smooth shaded polygons with vertex colour and alpha blending.
There are no textures: detail comes from geometry.

## State

A running skeleton. You can drive a placeholder train over the first stretch,
Howard Street to Dempster Street (4.9 miles, today's CTA Yellow Line), on the real
alignment and the real gradients.

- Renderer: flat and smooth shading, z-buffer, blended pass, distance fog.
- World: built in 200 m sections ahead of the train and released behind it.
  Positions are double precision and drawn relative to the camera, ready for 143 km.
- Track: alignment from OpenStreetMap, heights from USGS 3DEP (see `docs/DATA.md`).
- Train: four articulated bodies on five trucks placed along the track by distance;
  traction, braking, resistance and gradient. A plain grey shell stands in for the
  Electroliner until it is modelled from the drawings.

Not there yet: everything beside the track (stations, bridges as structures,
buildings, poles and wire, third rail, signals), the second track's true position,
curve superelevation, speed limits, sound.

## Build

Needs clang with the wasm32 target, wasm-ld, make and python3.

    make          # web/electroliner.wasm
    make test     # native headless tests, including a drive from end to end
    make shots    # render views to build/shots/*.png with the software backend
    make serve    # http://localhost:8080
    make route    # regenerate the route table (FETCH=1 downloads the sources again)

Pushing to `main` publishes `web/` to GitHub Pages (`.github/workflows/pages.yml`);
the repository's Pages source must be set to "GitHub Actions".

Keys: `W`/`Up` power, `S`/`Down` brake, `Space` emergency brake, `C` camera, `R` restart.

## Layout

    src/            simulator, shared by the browser and native builds
    src/gen/        generated route table
    web/            browser host (WebGL 2) and the built .wasm
    tools/          route builder, PNG render tool
    tests/          native tests
    data/raw/       source data as downloaded
    docs/           data sources, reference notes, screenshots

The code is GPL-3.0. Map-derived data is under the ODbL; see `docs/DATA.md`.
