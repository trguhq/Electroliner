"""Source tags for buildings: what each one rests on. Tags are not exclusive: a building carries
every one that applies. The low byte says why we take it that a building stood there about 1950;
the high byte says what its outline and look rest on. src/scene.h repeats the values.

The one that matters for a setting is INVENTED: a generic building of its period and district
stands in for one that is gone, so hiding INVENTED hides every reconstruction."""
RECORD, DISTRICT, AIR, MAP, WRITTEN, ASSUMED = 0x0001, 0x0002, 0x0004, 0x0008, 0x0010, 0x0020
OUTLINE_TODAY, RECORD_TYPE, OUTLINE_AIR, PHOTOS, DRAWINGS, DESCRIBED, INVENTED = 0x0100, 0x0200, 0x0400, 0x0800, 0x1000, 0x2000, 0x8000
NAMES = [
    (RECORD, 'record', 'a public record (the assessor) dates the building to 1950 or before'),
    (DISTRICT, 'district', 'no record for the building itself; its district was built up by 1950 (a deduction from public data)'),
    (AIR, 'air-photo', 'a period air photograph shows a building, or a built-up block, here'),
    (MAP, 'period-map', 'a period map or plan shows it'),
    (WRITTEN, 'written', 'written sources: histories, registers, encyclopedias'),
    (ASSUMED, 'assumed', 'assumed from its surroundings, with nothing direct'),
    (OUTLINE_TODAY, 'outline-today', "outline from today's map: it still stands, or today's building on the lot lends its outline"),
    (RECORD_TYPE, 'record-type', 'type, storeys or wall material from a public record'),
    (OUTLINE_AIR, 'outline-air-photo', 'outline or position measured on a period air photograph or map'),
    (PHOTOS, 'photographs', 'modelled with the help of photographs'),
    (DRAWINGS, 'drawings', 'modelled with the help of architectural drawings or measured surveys'),
    (DESCRIBED, 'described', 'massing built by hand from cited heights, storeys and descriptions'),
    (INVENTED, 'invented', 'a generic building of its period and district stands in: a reconstruction'),
]
def text(mask): return '+'.join(n for b, n, _ in NAMES if mask & b)

def landmark(b):
    """Tags for a researched landmark, from the sources and the basis its data file records.
    Sources are web addresses, so this goes by what kind of page each is; a photograph printed on
    a written page is not counted separately."""
    srcs = ' '.join(b.get('sources') or []).lower()
    basis = ' '.join(str(b.get(k) or '') for k in ('coord_basis', 'notes', 'description')).lower()
    both = srcs + ' ' + basis
    m = DESCRIBED
    if any(k in srcs for k in ('wikipedia', 'encyclopedia', 'nrnom', 'nationalregister', 'chicagology', 'emke.uwm', 'hmdb', 'cinematreasures', 'landmark', 'history', 'emporis', 'skyscraper')) or srcs: m |= WRITTEN
    if 'openstreetmap' in srcs or 'osm ' in basis or 'osm way' in basis or 'osm building' in basis: m |= OUTLINE_TODAY
    air = any(k in both for k in ('ilhap', 'aerial', 'air photo', 'air photograph'))
    pmap = any(k in both for k in ('sanborn', 'historical_map', 'fire insurance', 'plat map', 'atlas'))
    if air: m |= AIR
    if pmap: m |= MAP
    if (air or pmap) and any(k in basis for k in ('measured', 'traced', 'outline', 'checked against')): m |= OUTLINE_AIR
    if any(k in both for k in ('habs', 'haer', 'drawing', 'blueprint', 'elevation drawing', 'floor plan')): m |= DRAWINGS
    if any(k in both for k in ('photo', 'flickr', 'commons.wikimedia', 'postcard', 'loc.gov/pictures', 'loc.gov/item', 'images')) and not (air and not any(k in both.replace('air photo', '').replace('aerial photo', '') for k in ('photo', 'flickr', 'postcard'))): m |= PHOTOS
    return m
