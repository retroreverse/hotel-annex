"""Hex dump of a data segment with its relocations:  nehex.py DLL SEG START END [WIDTH]"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE
n = NE(sys.argv[1]); seg = int(sys.argv[2]); a, b = (int(x, 16) for x in sys.argv[3:5]); w = int(sys.argv[5], 0) if len(sys.argv) > 5 else 16
d = n.segs[seg - 1]['data']
for i in range(a, b, w):
    r = d[i:min(i + w, b)]
    print('%04x' % i, r.hex(' '), ''.join(chr(c) if 32 <= c < 127 else '.' for c in r))
    for q in sorted((q['off'], q['type'], q['target']) for q in n.rels if q['seg'] == seg and i <= q['off'] < i + w): print('        +%02x type %d %s' % (q[0] - i, q[1], q[2]))
