"""Where the built code moves against the original (unreachable jumps and the like).   shift.py NAME"""
import sys
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
m = NT[sys.argv[1]]; A = PE(next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())); B = PE(HERE / m['product'] / 'out' / m['dll'])
fa, fb = A.functions(), B.functions(); last = 0; prev = None
for (a, _), (b, _) in zip(fa, fb):
    if b - a != last: print(f'{a:x}/{b:x} moved by {b - a}; the one before is {prev[0]:x}/{prev[1]:x} {A.exp.get(prev[0], "")}')
    last = b - a; prev = a, b
