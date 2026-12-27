#!/usr/bin/env python3
# Does the freight table still agree with the stations? The page numbers a freight's places by the stations of web/maps.json
# and the yards of web/freight.json, and leaves the four freight locomotives out of the train list when that numbering is not
# the simulator's own (web/electroliner.js, FREIGHT_ST). That happened when four stations were moved (0.2.99) and only a
# browser showed it, so the same comparison is made here, by `make check`. The cure is `make freightjson`.
import json, os, sys
WEB = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'web')
stations = json.load(open(os.path.join(WEB, 'maps.json')))['route']['stations']
table = json.load(open(os.path.join(WEB, 'freight.json')))
howard = next(q['s'] for q in stations if q['name'] == 'Howard Street')
here = sorted([(q['s'], q['name']) for q in stations if not q.get('l') and q['s'] > howard + 500]
              + [(p['s'], p['name']) for p in table['points']])
bad = [name + ' (%.0f m off)' % (s - t) for (s, name), t in zip(here, table['places']) if abs(s - t) >= 150]
if len(here) != len(table['places']): bad.append('%d places here, %d in the table' % (len(here), len(table['places'])))
print('freight table: %d places, %s' % (len(here), 'they agree' if not bad else 'NOT as the stations are now: ' + '; '.join(bad[:4])))
if bad: print('run `make freightjson` and commit web/freight.json')
sys.exit(1 if bad else 0)
