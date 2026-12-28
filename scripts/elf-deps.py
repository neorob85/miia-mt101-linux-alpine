#!/usr/bin/env python3
"""elf-deps.py ROOT PROGRAM... : the ELF libraries (DT_NEEDED) the programs need, recursively, searched in
ROOT/lib and ROOT/usr/lib. Prints the relative paths, symbolic links included."""
import os
import subprocess
import sys

root, todo, seen, out = sys.argv[1], sys.argv[2:], set(), set()


def find(lib):
    for d in ('lib', 'usr/lib'):
        if os.path.lexists(os.path.join(root, d, lib)):
            return os.path.join(d, lib)
    sys.exit(f'library not found: {lib}')


while todo:
    rel = todo.pop()
    if rel in seen:
        continue
    seen.add(rel)
    out.add(rel)
    p = os.path.join(root, rel)
    while os.path.islink(p):  # follow the links and keep them all
        p = os.path.normpath(os.path.join(os.path.dirname(p), os.readlink(p)))
        out.add(os.path.relpath(p, root))
    r = subprocess.run(['readelf', '-dW', p], capture_output=True, text=True, check=True, env={**os.environ, 'LC_ALL': 'C'})
    todo += [find(line.split('[')[1].split(']')[0]) for line in r.stdout.splitlines() if '(NEEDED)' in line]
print('\n'.join(sorted(out)))
