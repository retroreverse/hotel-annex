"""Difference of one function without regard to the registers.   nd.py NAME ADDR(original) [ADDR(built)]"""
import difflib, re, sys
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
m = NT[sys.argv[1]]; ref = next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())
A, B = PE(ref), PE(HERE / m['product'] / 'out' / m['dll']); a = int(sys.argv[2], 16)
b = int(sys.argv[3], 16) if len(sys.argv) > 3 else [s for s, _ in B.functions()][[s for s, _ in A.functions()].index(a)]
R = re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i)\b')
def lst(p, s): return [t for _, t in p.listing(s)]
x, y = lst(A, a), lst(B, b); n = lambda L: [re.sub(r'^(j\w+|switch) .*', r'\1', re.sub(r'f[0-9a-f]{6}|d[0-9a-f]{6}', 'S', R.sub('r', t))) for t in L]
for op, i, j, k, l in difflib.SequenceMatcher(None, n(x), n(y), autojunk=False).get_opcodes():
    if op != 'equal':
        print(f'@{i}'); [print('   -', t) for t in x[max(0, i - 2):j]]; [print('   +', t) for t in y[max(0, k - 2):l]]
