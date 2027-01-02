# Working notes for this repository

- **Version:** `VERSION` holds the version shown on the start screen. Run `make bump` before
  every push of code (it also updates `web/version.txt`) and commit the result with the push.
  The last part counts pushes: 0.1.99 is followed by 0.2.0, and 0.99.99 by 1.0.0.
- **Before pushing:** `make check` (the quick tests, about a minute) must pass and `make` must
  have rebuilt `web/electroliner.wasm`. Run the full `make test` (it drives the whole line both
  ways, 15 minutes) only after changes to the track, the scene data or the streaming of the
  world; the project owner asked not to wait for it on every push. A new segment of line
  should be fully tested by driving that segment both ways (`make segment FROM=0 TO=1`); there is no need to drive the
  whole line again for it.
- **Testing in groups:** helpers' branches are merged into the work branch as they finish without a test run for each
  one. Helpers themselves run no tests, no web build and no final checks: they build only what they need to render
  their work, commit, push and report. The tests are run once for the whole group before a publish (`make check`, and one drive over each stretch whose
  track, ground or scene the group changed). The project owner asked for this on 22 December 2026, to save time.
  The scene is likewise rebuilt once, at publish time (`tools/build_scenes.py`: every line's at once), not at each
  merge and never by a helper: between publishes the work branch's scene files may lag the landmark records.
- **Publishing:** GitHub Pages deploys `web/` on every push to `main`. Work is committed on
  `claude/running-skeleton` and `main` is fast-forwarded to it. No pull requests unless asked. The site runs no check of its
  own before it puts a version up (the project owner, 2 January 2027: "if it's running the same check as you run, that's
  unnecessary"), so nothing else stops a bad version: `make check` must have passed, with no failure at all, on the very commit
  that is pushed live.
- **Test copy first:** every new version goes to electroliner.dev/test/ before it goes live. Its finished `web/` is
  copied to `web/test/` on `main`, with nothing else changed there, so the live page stays as it is. The project owner
  tries it there, and it goes live only on their word. (The project owner asked for this on 28 December 2026.) When several
  things are under way they are let finish and are merged, built and pushed together, once. The tests may run after the push to
  the test page, but before anything goes live. (The project owner, 29 December 2026.) It is pushed there and the owner told
  first; the checks run while they try it. (30 December 2026: "i test first you give it to me and run your test after".)
- **Not committed:** scans of the CERA bulletin, photographs, chicago-l.org maps, and raw
  downloads (OpenStreetMap extracts, elevation rasters, assessor records) which live in `build/`.
- **Look:** flat and smooth shading only, no textures on the 3D scene (the start screen's maps
  are bitmaps). Detail comes from geometry, vertex colour and alpha.
- **Landmarks:** no new landmark model is made without the project owner's word; one may be nominated to them, with the reason. What a scan of the
  photographs finds missing goes in as ordinary buildings at their measured size and height. (The project owner, 31 December 2026: "looks like
  ordinary buildings will do, just the right size. don't make new landmarks without asking"; "feel free to nominate buildings for landmark though".)
- **Words in the page:** short. A train's description in the chooser says what the train is, what it does and a quirk
  or two, in a sentence or two (about 100 characters, as the Electroliner's is); no explanatory paragraphs in
  Settings or the menus. The project owner has asked for this more than once.
- **Languages:** every version is translated into the languages of `languages.txt`, as a fixed step before it is published. No word the page shows
  stands in the code: a new one gets a label and a note in `lang/english/labels.txt`, and the code asks for it by the label (`T('hud.power')`).
  Then `python3 tools/languages.py status` says what is new or has changed. Only that is translated (`status --todo SLUG` writes it out,
  `fill SLUG FILE` puts it in); a wording marked as changed by hand is the owner's and is left alone; the translated `about.md`, `news.md` and `help.md`
  are made anew where their English has changed (until then the page shows the English one). Last `made SLUG ...` and `build`; `lang/` and `web/lang/` are
  committed. (The project owner asked for this on 29 December 2026: "it should be part of any update to the game".)
- **Driving views:** the camera is where the driver sits, inside the cab, and every new cab's view is rendered and
  looked at before it is published.

