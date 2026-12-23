#!/usr/bin/env python3
"""Next version number: the last part counts every push; 0.1.99 is followed by 0.2.0 and 0.99.99 by 1.0.0."""
import os
p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'VERSION')
a, b, c = (int(x) for x in open(p).read().strip().split('.'))
c += 1
if c > 99: c = 0; b += 1
if b > 99: b = 0; a += 1
open(p, 'w').write('%d.%d.%d\n' % (a, b, c))
# the page asks for its script by version, so browsers fetch the new one
import re
h = os.path.join(os.path.dirname(p), 'web/index.html')
s = open(h).read()
s = re.sub(r'(electroliner|sound|music|music_hymns|music_orch|phonograph)\.js\?v=[0-9.]+', lambda m_: '%s.js?v=%d.%d.%d' % (m_.group(1), a, b, c), s)
# the moment of this bump, which is made at each publish: the About page prints it after the version, as the reader's own date
import datetime
now = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
s, n = re.subn(r'data-published="[^"]*"', 'data-published="%s"' % now, s)
if not n: s = s.replace('<div id="loading" ', '<div id="loading" data-published="%s" ' % now, 1)
open(h, 'w').write(s)
print('%d.%d.%d' % (a, b, c))
