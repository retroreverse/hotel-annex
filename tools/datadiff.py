"""Bytes of the initialised data that differ: addresses, never the values.   dataddiff.py NAME"""
import sys
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
m = NT[sys.argv[1]]; ref = next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())
A, B = PE(ref), PE(HERE / m['product'] / 'out' / m['dll'])
for s in ('DATA', 'CODE', '.edata'):
    a, n, r, _ = A.sec[s]; _, k, q, _ = B.sec[s]; d = [i for i in range(min(n, k)) if A.b[r + i] != B.b[q + i]]
    print(s, len(d), ' '.join(f'{a + i:x}' for i in d[:40]))
