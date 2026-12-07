# Fetches upstream's MCOimg v4 codec, and every file of the app it imports,
# from HDDen/meshcore-open at a fixed commit into lib/ (with the gh CLI).
# Usage: python3 fetch.py [commit]
import os, re, subprocess, sys

rev = sys.argv[1] if len(sys.argv) > 1 else '6d0ab86aecda0e70b28318bc4778d59fb83b5cdf'
here = os.path.dirname(os.path.abspath(__file__))
todo = ['lib/helpers/mcoimg_v4_codec.dart', 'lib/helpers/mcoimg_v4_model.dart']
seen = set()
while todo:
    f = todo.pop()
    if f in seen:
        continue
    seen.add(f)
    r = subprocess.run(['gh', 'api', f'repos/HDDen/meshcore-open/contents/{f}?ref={rev}',
                        '-H', 'Accept: application/vnd.github.raw'], capture_output=True)
    if r.returncode:
        sys.exit(f'fetch.py: {f}: {r.stderr.decode().strip()}')
    out = os.path.join(here, f)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'wb') as o:
        o.write(r.stdout)
    for m in re.finditer(rb"^(?:import|export|part) '([^']+)'", r.stdout, re.M):
        p = m.group(1).decode()
        if p.startswith('package:meshcore_open/'):
            todo.append('lib/' + p[len('package:meshcore_open/'):])
        elif not p.startswith(('dart:', 'package:')):
            todo.append(os.path.normpath(os.path.join(os.path.dirname(f), p)))
print(len(seen), 'files from', rev)
