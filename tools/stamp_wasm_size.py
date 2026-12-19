#!/usr/bin/env python3
"""Write web/electroliner.wasm's size into web/index.html (the loading screen's data-wasm-bytes): the server sends
the file compressed, and the browser then sees only the compressed size, so the page could not tell how far its
download had come."""
import os, re
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = os.path.join(ROOT, 'web/index.html')
n = os.path.getsize(os.path.join(ROOT, 'web/electroliner.wasm'))
s = open(p).read()
t = re.sub(r'data-wasm-bytes="[0-9]*"', 'data-wasm-bytes="%d"' % n, s)
if t != s: open(p, 'w').write(t)
