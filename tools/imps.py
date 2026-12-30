"""Imports and exports of the original and the built module side by side.   imps.py NAME"""
import sys
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
n = sys.argv[1]; m = NT[n]
A = PE(next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())); B = PE(HERE / m['product'] / 'out' / m['dll'])
ia, ib = [v for _, v in sorted(A.imp.items())], [v for _, v in sorted(B.imp.items())]
print('only original:', sorted(set(ia) - set(ib))); print('only built:', sorted(set(ib) - set(ia))); print('same order:', ia == ib, 'dlls', A.dlls, B.dlls, A.modname, B.modname)
ea, eb = [x[:2] for x in sorted(A.exports)], [x[:2] for x in sorted(B.exports)]
print('exports same:', ea == eb); 
if ea != eb: print(ea, '\n', eb)
