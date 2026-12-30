"""Where the code of a segment differs, built against original.

    dcmp.py NAME [segment] [context] [x]

By default other addresses of data and code do not count, and the places of the local variables are compared by
function: "locals built -> original".  With x every difference is shown."""
import difflib, re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from nedis import listing
B = Path(__file__).resolve().parent.parent / 'w2hotel-dos'


def text(path, seg):
    out = []
    for a, n, t, note in listing(path, seg):
        t = re.sub(r'^(j\w+|loop\w*|call) 0x([0-9a-f]+)$', lambda m: f'{m[1]} {int(m[2], 16) - a:+x}', t)
        out.append((a, t + ('   ; ' + note if note else '')))
    return out


def skeleton(t):
    t = re.sub(r'^(j\w+|loop\w*|call) [+-].*', r'\1', t)
    t = re.sub(r'\[bp-0x[0-9a-f]+\]', '[local]', t)
    t = re.sub(r'^(enter) .*', r'\1', t)
    return re.sub(r'(?<![+-])0x[0-9a-f]{2,}|(?<=[xi][+-])0x[0-9a-f]{2,}|S\d+:[0-9A-F]{4}', 'N', t)


if __name__ == '__main__':
    name = sys.argv[1]; seg = int(sys.argv[2]) if len(sys.argv) > 2 else 1; ctx = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    exact = len(sys.argv) > 4; skel = (lambda t: t) if exact else skeleton
    a, b = text(B / f'out/{name}.DLL', seg), text(B / f'ref/{name}.DL_', seg)
    s = difflib.SequenceMatcher(None, [skel(t) for _, t in a], [skel(t) for _, t in b], autojunk=False); n = 0
    for g in s.get_grouped_opcodes(ctx):
        n += 1; print(f'@@ {a[g[0][1]][0]:04x} {b[g[0][3]][0]:04x}')
        for op, i, j, k, l in g:
            if op == 'equal': print(*('   ' + t for _, t in a[i:j]), sep='\n')
            else:
                for _, t in a[i:j]: print(' - ' + t)
                for _, t in b[k:l]: print(' + ' + t)
    if not exact:
        start, starts = b[0][0], []
        for (x, t), (y, _) in zip(b, b[1:] + [(0, '')]):
            starts.append(start)
            if t == 'retf': start = y
        maps, small = {}, []
        for i, j, size in s.get_matching_blocks():
            for q in range(size):
                t, u = a[i + q][1], b[j + q][1]; f = starts[j + q]
                for v, w in zip(re.findall(r'\[bp-0x([0-9a-f]+)\]', t), re.findall(r'\[bp-0x([0-9a-f]+)\]', u)): maps.setdefault(f, {}).setdefault(v, set()).add(w)
        for f, m in maps.items():
            if any(w != {v} for v, w in m.items()):
                print(f'locals {f:04x}:', ' '.join(f'{v}->{"/".join(sorted(w))}' for v, w in sorted(m.items(), key=lambda x: int(x[0], 16)) if w != {v}))
    print(n, 'places differ')
