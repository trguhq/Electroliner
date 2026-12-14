# Working notes for this repository

- **Version:** `VERSION` holds the version shown on the start screen. Run `make bump` before
  every push of code (it also updates `web/version.txt`) and commit the result with the push.
  The last part counts pushes: 0.1.99 is followed by 0.2.0, and 0.99.99 by 1.0.0.
- **Before pushing:** `make test` must pass and `make` must have rebuilt `web/electroliner.wasm`.
- **Publishing:** GitHub Pages deploys `web/` on every push to `main`. Work is committed on
  `claude/running-skeleton` and `main` is fast-forwarded to it. No pull requests unless asked.
- **Not committed:** scans of the CERA bulletin, photographs, chicago-l.org maps, and raw
  downloads (OpenStreetMap extracts, elevation rasters, assessor records) which live in `build/`.
- **Look:** flat and smooth shading only, no textures on the 3D scene (the start screen's maps
  are bitmaps). Detail comes from geometry, vertex colour and alpha.
