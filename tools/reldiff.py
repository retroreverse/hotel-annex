"""Relocations and data bytes that differ:  reldiff.py NAME [segment]"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE
B = Path(__file__).resolve().parent.parent / 'w2hotel-dos'; name = sys.argv[1]
x, y = NE(B / f'out/{name}.DLL'), NE(B / f'ref/{name}.DL_')
for i in range(len(y.segs)):
    if len(sys.argv) > 2 and int(sys.argv[2]) != i + 1: continue
    r, s = [{(q['off'], q['type']): q['target'] for q in z.rels if q['seg'] == i + 1} for z in (x, y)]
    bad = [(k, r.get(k), s.get(k)) for k in sorted(set(r) | set(s)) if r.get(k) != s.get(k)]
    for k, a, b in bad[:25]: print(f'segment {i + 1} {k[0]:04x} type {k[1]}: {a}  original {b}')
    if not y.segs[i]['code']:
        a, b = x.segs[i]['data'], y.segs[i]['data']
        d = [j for j in range(min(len(a), len(b))) if a[j] != b[j]]
        if d or len(a) != len(b): print(f'segment {i + 1}: first at {d[:1]}', a[max(0, (d or [0])[0] - 16):][:80], b[max(0, (d or [0])[0] - 16):][:80], sep='\n   ')
