#!/usr/bin/env python3
"""One building file of the kit as the game draws it, by itself, in a few seconds (tools/kitview.cpp says what a view is).
usage: kit_view.py file.json out.png [az,el,dist[,fov[,at]] ...] [HOUR=21] [FINE=0|1|2] [SIZE=900x700] [EYE=x,z,h] [LIGHT=az,el]
       az: the compass bearing one looks from (0 from the north, 90 from the east, 180 from the south); el: degrees up; dist: metres (0: as far as shows it whole)
       without a view: from the north-east, the south-east and the south-west
The tables of that file alone are made and compiled in a folder of their own, so several may be at it at once."""
import os, sys, subprocess, tempfile, shutil
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, HERE)
import build_kit, contextlib, io
OBJ = os.environ.get('KIT_OBJ') or os.path.join(ROOT, 'build/native/src')      # where kit.o, smoke.o, mesh.o, gfx_soft.o, platform_native.o and kitview.o lie (make build/kitview)


def main(a):
    env = dict(os.environ); env.update(dict(x.split('=', 1) for x in a if '=' in x and not x.endswith('.json'))); a = [x for x in a if '=' not in x or x.endswith('.json')]
    if len(a) < 2: print(__doc__); return 2
    src, out, views = a[0], os.path.abspath(a[1]), a[2:] or ['45,12,0', '135,12,0', '225,12,0']; d = tempfile.mkdtemp(prefix='kit_')
    try:
        said = io.StringIO()
        try:
            with contextlib.redirect_stdout(said): build_kit.main([src], os.path.join(d, 'tables.cpp'))
        except AssertionError as e: print(said.getvalue().strip() + '\n' + str(e)); return 1
        c = subprocess.run(['g++', '-std=c++17', '-O1', '-I', os.path.join(ROOT, 'src'), os.path.join(d, 'tables.cpp')] + [q for q in (os.path.join(OBJ, o + '.o') for o in ('kitview', 'kit', 'smoke', 'mesh', 'gfx_soft', 'platform_native')) if os.path.exists(q)] + ['-lm', '-o', os.path.join(d, 'view')], capture_output=True, text=True)
        if c.returncode: print(c.stderr[:1500]); return 1
        r = subprocess.run([os.path.join(d, 'view'), out, '0'] + views, env=env, capture_output=True, text=True); print((r.stdout + r.stderr).strip()); return r.returncode
    finally: shutil.rmtree(d, ignore_errors=True)


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
