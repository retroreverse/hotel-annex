"""Initialised data of a PE module, item by item: pointers, strings, numbers.   dd.py file.DLL LO HI"""
import sys, re
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent
p = PE(sys.argv[1]); p.functions()
if sys.argv[2:] == ['app']:                                  # from the version string to the runtime's data
    i = p.b.find(b'[[[DLLVERSION'); a = p.data + i - p.sec['DATA'][2]; hi = p.data + p.b.find(b'__GetExceptDLLinfo', i) - p.sec['DATA'][2] - 0x160
else: a, hi = int(sys.argv[2], 16), int(sys.argv[3], 16)
nm = {}; f = HERE / 'names' / (Path(sys.argv[1]).stem.lower() + '.txt')
if f.exists(): nm = {int(l.split()[0], 16): l.split()[1] for l in f.read_text().splitlines() if l.strip() and l[0] != '#'}
refs = {p.dw(r) for r in p.rel}; line = []; start = a
def flush():
    global line
    if line: print(f'{start:x} {nm.get(start, "")}: ' + ' '.join(line)); line = []
i = p.b.find(b'[[[DLLVERSION'); pid = p.data + i + 24 - p.sec['DATA'][2] if i >= 0 else 0        # the product's number and code: never shown
skip = range(pid, pid + 4 + len(p.cstr(pid + 4)) + 1) if pid else ()
sec = p.sec['DATA']; k = p.b.find(b'%s SERIAL INVALID!')
if k >= 0:                                                   # the digits of a code
    for m in re.finditer(rb'[A-Z2-9]{32}', p.b): t = p.data + m.start() - sec[2]; skip = [*skip, *range(t, t + 32)]
skip = set(skip)
while a < hi:
    o = p.off(a)
    if o is None: break
    if a in skip:
        flush()
        while a in skip: a += 1
        line.append('(hidden)'); flush(); continue
    if a in refs or a in nm: flush(); start = a
    if not line: start = a
    if a in p.rel: line.append('&' + (nm.get(p.dw(a)) or p.sym(p.dw(a), nm))); a += 4; continue
    e = p.b.index(b'\0', o); s = p.b[o:e]
    lim = min([x for x in refs if x > a] + [hi]) - a
    if len(s) >= 2 and all(32 <= c < 127 or c in (7, 8, 9, 10, 13, 27) or c > 160 for c in s) and e - o < lim + 0 or (len(s) == 1 and a in refs and lim == 2):
        line.append(repr(s.decode('latin1')).replace("\\x1b", "\\e")); a += len(s) + 1; continue
    if a % 4 == 0 and not any(x in refs or x in p.rel for x in range(a + 1, a + 4)): 
        v = p.dw(a); line.append(str(v if v < 1 << 31 else v - (1 << 32)) if v < 100000 or v > 0xffff0000 else hex(v)); a += 4
    else: line.append(f'b{p.b[o]}'); a += 1
    if len(line) > 40: flush()
flush()
