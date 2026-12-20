#!/usr/bin/env python3
"""Fail the web build if web/electroliner.wasm asks the page for anything the page does not give it.

The module is linked with --allow-undefined, so a call the freestanding build cannot resolve (a maths library function such
as asin or acos, reached through a __builtin_) links without complaint and becomes an import; the page's `env`
(web/electroliner.js) then has nothing for it, WebAssembly.instantiate fails and the page never starts. The names the page
gives are read from its `const env = {` object (its own keys and its methods), so the two stay in step.
"""
import os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')


def leb(b, i):
    r = s = 0
    while True:
        x = b[i]; i += 1; r |= (x & 0x7f) << s; s += 7
        if x < 0x80: return r, i


def imports(path):
    b = open(path, 'rb').read(); out = []; i = 8
    while i < len(b):
        sid = b[i]; i += 1; sz, i = leb(b, i); end = i + sz
        if sid == 2:                                                   # the import section
            n, j = leb(b, i)
            for _ in range(n):
                ml, j = leb(b, j); mod = b[j:j + ml].decode(); j += ml
                fl, j = leb(b, j); name = b[j:j + fl].decode(); j += fl
                kind = b[j]; j += 1
                if kind == 0: _, j = leb(b, j)                       # a function: its type
                elif kind == 1: j += 1; f2 = b[j]; j += 1; _, j = leb(b, j); j = leb(b, j)[1] if f2 & 1 else j     # a table
                elif kind == 2: f2 = b[j]; j += 1; _, j = leb(b, j); j = leb(b, j)[1] if f2 & 1 else j             # a memory
                elif kind == 3: j += 2                                 # a global
                out.append((mod, name, kind))
        i = end
    return out


def page_env(js):
    m = re.search(r'const env = \{(.*?)\n  \};', js, re.S)
    if not m: sys.exit('check_wasm_imports: the page\'s `const env = {` object was not found in web/electroliner.js')
    body = m.group(1)
    names = set(re.findall(r'(?:^|[\s,{])([A-Za-z_]\w*)\s*:', body)) | set(re.findall(r'^\s{4}([A-Za-z_]\w*)\s*\(', body, re.M))
    return names


if __name__ == '__main__':
    have = page_env(open(os.path.join(ROOT, 'web/electroliner.js')).read())
    wanted = imports(os.path.join(ROOT, 'web/electroliner.wasm'))
    missing = sorted('%s.%s' % (m_, n_) for m_, n_, k_ in wanted if k_ == 0 and (m_ != 'env' or n_ not in have))
    if missing:
        sys.exit('web/electroliner.wasm imports what the page does not give it: %s\n'
                 '(a maths library call through a __builtin_? use the m_ helpers in src/base.h or a local version)' % ', '.join(missing))
    print('wasm imports: %d, all given by the page' % len(wanted))
