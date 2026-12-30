"""How the locals of the function at an address of the original are used: slots.py NAME SEG ADDR [built address]"""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from nedis import listing
B = Path(__file__).resolve().parent.parent / 'w2hotel-dos'
def show(f, seg, start):
    n = 0
    seen = {}
    for a, _, t, note in listing(f, seg, start, start + 0x2000):
        for v in re.findall(r'\[bp-0x([0-9a-f]+)\]', t): seen.setdefault(int(v, 16), []).append(f'{a:04x} {t}')
        if t == 'retf': break
    for v, l in sorted(seen.items()): print(f'-{v:x}: {len(l)}x', ' | '.join(l[:4]))
name, seg, start = sys.argv[1], int(sys.argv[2]), int(sys.argv[3], 16)
show(B / f'ref/{name}.DL_', seg, start)
if len(sys.argv) > 4: print('built'); show(B / f'out/{name}.DLL', seg, int(sys.argv[4], 16))
