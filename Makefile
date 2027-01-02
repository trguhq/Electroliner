# Electroliner - North Shore Line simulator
#   make         build web/electroliner.wasm
#   make check   the quick tests (about a minute): do this before every push
#   make segment FROM=0 TO=1   drive one segment both ways between two stops (by index along the line): for a new segment
#   make test    the full tests, driving the whole line both ways (15 minutes): after changes to track, scene data or streaming
#   make shots   render views to build/shots/*.png with the software backend
#   make serve   serve web/ on http://localhost:8080
#   make bump    next version number (do this before every push)
#   make maps    redraw the start screen's maps (needs build/scene_map.json from tools/build_scene.py)
#   make towers  set out the switch towers (src/gen/switch_towers.cpp) from data/switch_towers*.json, and check each stands
#                clear of every track (tools/check_switch_towers.py: run it after any change to the tracks)
#   make route   rebuild the route table from map and elevation data (add FETCH=1 to download)
#   make languages   the page's words in every language: lang/ and languages.txt made into what the page loads (every `make` does it).
#                What each language still wants: python3 tools/languages.py status
CXX      := clang++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -fno-exceptions -fno-rtti
CORE     := src/mesh.cpp src/quality.cpp src/route.cpp src/world.cpp src/shore_land.cpp src/gen/shore_land.cpp src/streams.cpp src/gen/streams.cpp src/buildings.cpp src/traffic.cpp src/train.cpp src/control.cpp src/limits.cpp src/cta.cpp src/nsl.cpp src/gen/timetable.cpp src/sim.cpp src/sound.cpp src/branch.cpp src/freight.cpp src/freight_run.cpp src/freight_move.cpp src/gen/freight_moves.cpp src/gen/nsl_courses.cpp src/gen/route_howard_dempster.cpp src/gen/scene_howard_dempster.cpp src/gen/stars.cpp src/gen/branches.cpp src/gen/junctions.cpp src/gen/cta_paths.cpp src/gen/passing.cpp src/gen/old_stations.cpp src/skyline.cpp src/smoke.cpp src/snow.cpp src/gen/skyline.cpp src/gen/placards.cpp src/wrigley.cpp src/depot.cpp src/gasholder.cpp src/watertower.cpp src/church.cpp src/uptown.cpp src/loyola.cpp src/line.cpp src/gen/line_evanston.cpp src/gen/route_evanston.cpp src/gen/scene_evanston.cpp src/gen/timetable_evanston.cpp src/gen/line_ravenswood.cpp src/gen/route_ravenswood.cpp src/gen/rails_ravenswood.cpp src/gen/views_evanston.cpp src/gen/views_ravenswood.cpp src/gen/scene_ravenswood.cpp src/ev_stations.cpp src/gen/l_stations.cpp src/evanston.cpp src/mart.cpp src/loop_towers.cpp src/theatres.cpp src/edgewater_nash.cpp src/oscar_mayer.cpp src/field_gardens.cpp src/bryn_mawr.cpp src/river_towers.cpp src/michigan_towers.cpp src/lasalle_towers.cpp src/straus.cpp src/belmont.cpp src/wilson.cpp src/harrison.cpp src/howard_theatres.cpp src/armory.cpp src/field_onelasalle.cpp src/foreman_bankers.cpp src/opera_morrison.cpp src/mather_furniture.cpp src/dexter_isabella.cpp src/mcjunkin.cpp src/sewage_works.cpp src/skokie.cpp src/holy_name.cpp src/tower18.cpp src/switch_tower.cpp src/switch_stand.cpp src/gen/switch_towers.cpp src/fields.cpp src/gen/fields.cpp src/gen/fences.cpp src/farm.cpp src/navy_camps.cpp src/gen/navy_camps.cpp src/gen/culverts.cpp src/gen/farms.cpp src/cnw.cpp src/gen/cnw_paths.cpp src/gen/cnw_bank.cpp src/milwaukee_towers1.cpp src/milwaukee_towers2.cpp src/riverview.cpp src/kit.cpp src/gen/kit.cpp src/gen/far_city.cpp src/gen/lakefront.cpp src/gen/far_ravenswood.cpp
HEADERS  := $(wildcard src/*.h) tools/png.h
NATIVE   := $(CORE) src/platform_native.cpp src/gfx_soft.cpp
WASM     := $(CORE) src/platform_wasm.cpp src/main_wasm.cpp
WASMOBJ  := $(patsubst %.cpp,build/wasm/%.o,$(WASM))
NATIVEOBJ := $(patsubst %.cpp,build/native/%.o,$(NATIVE))

TEXTS    := $(patsubst %,web/%,$(wildcard about.md news.md help.md))

all: web/electroliner.wasm web/version.txt $(TEXTS) languages

# the version shown on the start screen; `make bump` before every push
web/version.txt: VERSION
	cp VERSION $@

# the About page shows the about.md at the top of the repository, News the news.md, Help the help.md (each if it is there); the site is served from web/. Copied every time
# (it is edited on GitHub, and on a fresh checkout both files bear the same time, so make could take the copy as current)
web/about.md web/news.md web/help.md:
	cp $(notdir $@) $@

# the page's words (lang/<language>/labels.txt and the translated texts there) into web/lang/ and, for the English, web/index.html. Every
# time, as the texts above; after the program, whose size is written into web/index.html too (`make -j` would do both at once)
languages: | web/electroliner.wasm
	python3 tools/languages.py build

bump:
	python3 tools/bump_version.py
	cp VERSION web/version.txt

maps:
	python3 tools/build_maps.py

build/wasm/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	clang++ --target=wasm32 $(CXXFLAGS) -ffreestanding -fno-builtin -nostdlib -fno-threadsafe-statics -fvisibility=hidden -c $< -o $@

# __wasm_call_ctors is exported for the page to run once, as soon as the program is made. Left to itself wasm-ld
# makes a module with no entry point a "command" and wraps every export in a call to it, so that every frame set the
# static objects back to their first state (until 0.2.47 that emptied the name boards' cache each frame, and the boards
# were built afresh every frame and never let go: the page's memory grew without end while a name was in view)
web/electroliner.wasm: $(WASMOBJ)
	wasm-ld --no-entry --allow-undefined --export=__heap_base --export=__wasm_call_ctors -z stack-size=1048576 --strip-all -o $@ $(WASMOBJ)
	python3 tools/check_wasm_imports.py
	python3 tools/stamp_wasm_size.py

# the native programs (the tests, the renderer) keep their objects as the web build does, so that a change to one source
# compiles that one and not the generated data again (make -j4 compiles them side by side)
build/native/%.o: %.cpp $(HEADERS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test: tests/test_main.cpp $(NATIVEOBJ) $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_main.cpp $(NATIVEOBJ) -lm -o $@

build/shot: tools/shot.cpp $(NATIVEOBJ) $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tools/shot.cpp $(NATIVEOBJ) -lm -o $@

# one building of the kit by itself (docs/KIT.md)
KITVIEW  := $(patsubst %,build/native/%.o,tools/kitview src/kit src/smoke src/gen/kit src/mesh src/gfx_soft src/platform_native)
build/kitview: $(KITVIEW)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(KITVIEW) -lm -o $@

test: build/test
	./build/test

# the quick check: everything but the long drives, and the page's freight table against the stations
check: build/test
	./build/test quick
	python3 tools/check_freight_table.py

# one segment driven both ways between two stops: make segment FROM=0 TO=1
segment: build/test
	./build/test segment $(FROM) $(TO)

shots: build/shot
	@mkdir -p build/shots
	./build/shot build/shots $(ONLY)

serve: all
	python3 -m http.server 8080 --directory web

route:
	python3 tools/build_route.py $(if $(FETCH),--fetch)

# The freight runs for the chooser (web/freight.json), written out of the simulator's own tables (src/freight_run.cpp):
# run it after any change to the freight timetable or to the stations.
freightjson: build/shot
	FREIGHTJSON=1 ./build/shot build/freightjson none | sed -n '/^{/,$$p' > web/freight.json.new
	python3 -c "import json; f = json.load(open('web/freight.json.new')); assert f['trains'] and f['points'] and f['places']"
	mv web/freight.json.new web/freight.json

towers:
	python3 tools/build_switch_towers.py
	python3 tools/check_switch_towers.py | sed -n '/^Summary/,$$p'

clean:
	rm -rf build/wasm build/test build/shot build/shots

.PHONY: check
.PHONY: all test shots serve route towers clean bump maps languages web/about.md web/news.md web/help.md
