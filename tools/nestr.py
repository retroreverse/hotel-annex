"""Strings of the data segments of a DLL:  nestr.py DLL [segment...]"""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE
n = NE(sys.argv[1]); want = [int(x) for x in sys.argv[2:]]
for s in n.segs:
    if s['code'] or want and s['n'] not in want: continue
    d = s['data']; print(f'== segment {s["n"]}: {len(d)} bytes, allocation {s["alloc"]}')
    out, p = [], 0
    for m in re.finditer(rb'[\x20-\x7e\r\n\t\x1b]{4,}\0', d):
        gap = d[p:m.start()]
        if gap.strip(b'\0'): out.append(f'  {p:04x} raw {len(gap)} bytes')
        elif gap: out.append(f'  {p:04x} {len(gap)} zero bytes')
        out.append(f'  {m.start():04x} {m[0][:-1]!r}'); p = m.end()
    if d[p:].strip(b'\0'): out.append(f'  {p:04x} raw {len(d) - p} bytes')
    elif len(d) > p: out.append(f'  {p:04x} {len(d) - p} zero bytes')
    print('\n'.join(out))
