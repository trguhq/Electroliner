#!/usr/bin/env python3
"""Rebuild the scenes of every line at once, then what reads them: which rows of each the other lines show (tools/line_views.py), and the name boards.

A line that leaves the main line has a scene of its own (LINE=... tools/build_scene.py), and what it leaves out is what the
main line's finished scene has before the place where they part. So the scenes used to be built one after the other. Here
they start together: a branch line's builder does all the rest of its work first and only then waits for the main scene
(MAIN_SCENE_DONE names the file that says it is finished, and with what result).

    python3 tools/build_scenes.py                 every line that has a scene
    python3 tools/build_scenes.py evanston        the main line and those named
    python3 tools/build_scenes.py --only NAME ... those named, by the main line's scene as it stands
What each says goes to build/scene_LINE.log. The raw downloads (build/scene, build/air, build/heights) must be there."""
import glob, os, subprocess, sys, tempfile, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); BUILDER = os.path.join(ROOT, 'tools/build_scene.py')
def branch_lines():
    """the lines that leave the main line and have a scene"""
    return sorted(os.path.basename(f)[6:-4] for f in glob.glob(os.path.join(ROOT, 'src/gen/scene_*.cpp')) if not f.endswith('scene_howard_dempster.cpp'))
def main(argv):
    only = '--only' in argv; names = [a for a in argv if not a.startswith('-')] or branch_lines(); os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
    fd, done = tempfile.mkstemp(prefix='main_scene_'); os.close(fd); os.remove(done); t0 = time.time(); jobs = {}
    def start(line):
        env = dict(os.environ, LINE=line, MAIN_SCENE_DONE=done if line and not only else ''); log = open(os.path.join(ROOT, 'build/scene_%s.log' % (line or 'main')), 'w')
        jobs[line] = subprocess.Popen([sys.executable, '-B', BUILDER], env=env, stdout=log, stderr=subprocess.STDOUT, cwd=ROOT)
    for line in ([] if only else ['']) + names: start(line)
    failed = []; work = lambda: sum(os.times()[2:4]); spent = work()                                    # (the processor's time of the builders that have ended)
    while jobs:
        for line, job in list(jobs.items()):
            code = job.poll()
            if code is None: continue
            del jobs[line]; took = work() - spent; spent += took
            print('%-12s %s after %.0f s (%.0f s of work)' % (line or 'main line', 'built' if code == 0 else 'FAILED (exit %d): see build/scene_%s.log' % (code, line or 'main'), time.time() - t0, took), flush=True)
            if code: failed.append(line)
            if not line:
                with open(done + '.part', 'w') as f: f.write(str(code))
                os.replace(done + '.part', done)                                                     # (the others may go on, or give up)
        time.sleep(0.5)
    if os.path.exists(done): os.remove(done)
    if failed: return 1
    return any(subprocess.call([sys.executable, '-B', os.path.join(ROOT, 'tools', f)], cwd=ROOT) for f in ('line_views.py', 'build_placards.py'))      # (the second only when the first went well)
if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
