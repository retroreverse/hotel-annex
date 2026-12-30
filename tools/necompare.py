"""Compare two NE files: cmp, the header, and the segments (contents and relocations)."""
import subprocess, sys
from hashlib import sha256
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE


def compare(built, ref):
    a, b = Path(built).read_bytes(), Path(ref).read_bytes()
    rc = subprocess.run(['cmp', '-s', str(built), str(ref)]).returncode
    print(f'{Path(built).name}: {len(a)}/{len(b)} bytes, cmp -s exit {rc}', 'IDENTICAL' if not rc else 'DIFFERENT')
    print('   sha256', sha256(a).hexdigest(), '' if not rc else '(original ' + sha256(b).hexdigest() + ')')
    x, y = NE(Path(built)), NE(Path(ref))
    for i in range(max(len(x.segs), len(y.segs))):
        if i >= len(x.segs) or i >= len(y.segs): print(f'   segment {i + 1}: only in', 'original' if i >= len(x.segs) else 'build'); continue
        s, t = x.segs[i], y.segs[i]
        n = sum(p != q for p, q in zip(s['data'], t['data'])) + abs(s['size'] - t['size'])
        r = [sorted((q['off'], q['type'], str(q['target'])) for q in z.rels if q['seg'] == i + 1) for z in (x, y)]
        print(f'   segment {i + 1:2} {"code" if s["code"] else "data"}: {s["size"]}/{t["size"]} bytes, {n} differ, '
              f'{len(r[0])}/{len(r[1])} relocations{"" if r[0] == r[1] else " (different)"}, allocation {s["alloc"]}/{t["alloc"]}')
    if rc:
        for what in ('mods', 'names', 'entries'):
            if getattr(x, what) != getattr(y, what): print('  ', what, 'differ:', getattr(x, what), getattr(y, what))
    return rc


if __name__ == '__main__': sys.exit(compare(*sys.argv[1:3]))
