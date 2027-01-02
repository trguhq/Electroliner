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
 - Waters of later years on Chicago's south lakefront (relations of the map: tools/build_scene.py has them with a minus and two noughts): the lagoon dug in
   Northerly Island in 2015, where Meigs Field lay, and the harbor of 2012 at 31st Street.
 - The Chicago River downtown by today's banks, whose place the outlines of 1950 take (data/chicago_river_1950.json): the main stem with the water by its mouth, Wolf Point, Ogden Slip, the South Branch to 18th Street, the North Branch
   Canal and its turning basin; and DuSable Harbor of 2000, which was the open harbor.
 - Milwaukee, Chase Yard (90.45 to 90.65 mi): West Rosedale Avenue from South 6th Street to Chase Avenue, laid since in the
   place of the Chicago & North Western's two tracks along the Kinnickinnic, and South 5th Court, laid since across its yard
   (data/chase_yard_1950.json). The county's photograph of 1951 has the tracks and neither street; west of South 6th Street
   nothing goes on from them. The owner, 1 January 2027: "you can make that wonky street a train track with yard for the
   roundhouse".
"""
WAYS_NOT_IN_1950 = {21822942, 21857266, 187355540, 582944125, 582944138, 696077244,
                    1267964956, 1267964957, 1267964958, 1267964959, 1267964960, 1267964961,
                    21879948, 21854596, 21832178,
                    18991525, 683587809, 18996960,
                    -2105424200, -1777901500,
                    -1373010300, 1040239874, 401242573, -1346212500, -1346212501, 382710108, 1040139816, -227142500}
# ... of which these lie in the place of a railroad that passed under our line in 1950: our bridge there was over its tracks, and stands (tools/build_route.py)
RAILROAD_IN_1950 = {18991525}
# ... and the streets laid out since over farm land whose fields have been traced from the period photograph (tools/trace_fields.py)
import json as _json, math as _math, os as _os
_D = lambda f: _json.load(open(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', 'data', f)))
WAYS_NOT_IN_1950 |= {w[0] for w in _D('later_streets_1951.json')['ways']}
WAYS_NOT_IN_1950 |= set(_D('navy_camps.json')['ways_out'])      # today's streets where the navy's camps stood at Great Lakes, whose own are in that file (tools/navy_camps.py)
_L = _D('later_streets.json') if _os.path.exists(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', 'data', 'later_streets.json')) else {'ways': [], 'parts': []}
WAYS_NOT_IN_1950 |= {w[0] for w in _L['ways']}
# ... or that then reached only part of their length (tools/later_streets.py): way: its first and last point of 1950
PART_IN_1950 = {w[0]: (w[1], w[2], w[3]) for w in _L['parts']}
def as_in_1950(e):
    """a way of the map cut back to the part that was there (its points and nodes; only if it still has as many as when the part was found). A cut may
    fall between two points: 5.24 is that far on the way from point 5 to point 6, and gets a point and a node of its own there"""
    p = PART_IN_1950.get(e.get('id'))
    if p and len(e.get('geometry') or ()) == p[2]:
        g, a, b = e['geometry'], p[0], p[1]; i, j = _math.ceil(a), _math.floor(b); own = len(e.get('nodes') or ()) == p[2]
        at = lambda t: {k: g[int(t)][k] + (g[int(t) + 1][k] - g[int(t)][k]) * (t - int(t)) for k in ('lat', 'lon')}
        e['geometry'] = ([at(a)] if a < i else []) + g[i:j + 1] + ([at(b)] if b > j else [])
        if own: e['nodes'] = ([-2 * e['id']] if a < i else []) + e['nodes'][i:j + 1] + ([-2 * e['id'] - 1] if b > j else [])
    return e
# Streets of 1950 that today are carried on a bridge over one of those: Sheridan Road over the 24th Street connector at
# North Chicago. In 1950 the street lay on the ground there (the cut beneath is filled by tools/ground_1950.py), so the
# map's bridge tag is not taken. (The Chicago & North Western's span near it is of 1950 and stands: the Shore Line's
# two tracks passed under the C&NW to reach North Chicago Junction. The county's air photograph of 1946 shows that
# bridge 76 m north of where the connector now crosses the C&NW, on solid ground then; tools/build_branches.py draws
# the span from the tracks' own levels, not from a tag.)
NOT_BRIDGES_IN_1950 = {38134558}
# ... and the streets and bridges that the photographs show were not there where other things were read off them: old US 41's
# crossings on the level under today's expressway bridges, among them (data/found_1950.json, tools/found_buildings.py)
if _os.path.exists(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..', 'data', 'found_1950.json')):
    _F = _D('found_1950.json'); WAYS_NOT_IN_1950 |= set(_F.get('ways_out', [])); NOT_BRIDGES_IN_1950 |= set(_F.get('not_bridges', []))
    PART_IN_1950.update({w[0]: (w[1], w[2], w[3]) for w in _F.get('parts', [])})
# ... and those of the districts gone over building by building (tools/districts_1950.py)
import districts_1950 as _dis
PART_IN_1950.update({w['way']: (w['keep'][0], w['keep'][1], w['of']) for w in _dis.load(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), '..'))['streets_part']})
