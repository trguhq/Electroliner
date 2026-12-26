"""Single streets of later years, by their OpenStreetMap way ids, where a name will not do because the street itself is
old and only this part of it is not. Read by tools/build_scene.py (they are not drawn) and tools/build_route.py (the
railway does not bridge them, and they make no crossing).

 - North Chicago: 24th Street's connection from Commonwealth Avenue to Sheridan Road, with its loop. It is part of the
   IL 137 expressway's interchange (the expressway itself is left out by name in build_scene.py), laid across the site
   of Pettibone Yard and the North Shore's main line after the railroad went in 1963. The bulletin's track map has no
   street across the yard between 22nd Street and Buckley Road, and the air photograph of 1946 shows none. The owner,
   24 December 2026: "if that road with the ramp shouldn't be there remove it ... remove that whole loop, bridge,
   anything obviously that wasn't there".
 - North Chicago, west of the yard: Greenfield Lane, Neil Lane and Cable Place, a loop of today's laid out on the site
   of the wartime housing there. The photograph of 1946 has other drives on that ground and none of these; with
   Commonwealth Avenue gone from the yard (the yard's outline takes it) they were a road from nowhere to nowhere.
"""
WAYS_NOT_IN_1950 = {21822942, 21857266, 187355540, 582944125, 582944138, 696077244,
                    1267964956, 1267964957, 1267964958, 1267964959, 1267964960, 1267964961,
                    21879948, 21854596, 21832178}
# ... and the streets laid out since over farm land whose fields have been traced from the period photograph (tools/trace_fields.py)
import json as _json, os as _os
WAYS_NOT_IN_1950 |= {w[0] for w in _json.load(open(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', 'data', 'later_streets_1951.json')))['ways']}
# Streets of 1950 that today are carried on a bridge over one of those: Sheridan Road over the 24th Street connector at
# North Chicago. In 1950 the street lay on the ground there (the cut beneath is filled by tools/ground_1950.py), so the
# map's bridge tag is not taken. (The Chicago & North Western's span near it is of 1950 and stands: the Shore Line's
# two tracks passed under the C&NW to reach North Chicago Junction. The county's air photograph of 1946 shows that
# bridge 76 m north of where the connector now crosses the C&NW, on solid ground then; tools/build_branches.py draws
# the span from the tracks' own levels, not from a tag.)
NOT_BRIDGES_IN_1950 = {38134558}
