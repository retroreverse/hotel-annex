"""Compare two PE files: whole file (cmp -s), headers, sections, relocations.   python3 -I tools/pecompare.py built original"""
import struct, subprocess, sys
from hashlib import sha256
from pathlib import Path

def sections(b):
    pe = struct.unpack_from('<I', b, 60)[0]; n, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
    out = []
    for i in range(n):
        p = pe + 24 + opt + 40 * i; vs, rva, size, raw = struct.unpack_from('<4I', b, p + 8)
        out.append((b[p:p + 8].rstrip(b'\0').decode(), size, raw, vs))
    return struct.unpack_from('<I', b, pe + 8)[0], out

def diff(x, y): return sum(p != q for p, q in zip(x, y)) + abs(len(x) - len(y))

def compare(built, original):
    A, B = Path(original).read_bytes(), Path(built).read_bytes()
    same = subprocess.run(['cmp', '-s', str(built), str(original)]).returncode
    (ta, sa), (tb, sb) = sections(A), sections(B)
    first = min(s[2] for s in sa)
    parts = [f'hdr {diff(A[:first], B[:first])}'] + [f'{a[0]} {a[1]}/{b[1]}:{diff(A[a[2]:a[2] + a[1]], B[b[2]:b[2] + b[1]])}' for a, b in zip(sa, sb)]
    print(f'{Path(built).name}: {len(A)}/{len(B)} bytes, stamp {ta:08x}/{tb:08x}, differing bytes: ' + ', '.join(parts))
    print(f'  sha256 original {sha256(A).hexdigest()}\n  sha256 built    {sha256(B).hexdigest()}\n  cmp -s exit {same}' + (' IDENTICAL' if not same else ''))
    return same

if __name__ == '__main__': sys.exit(compare(*sys.argv[1:3]))
