#!/usr/bin/env python3
"""Compare the 26 DLLs that were built with the originals, extracted afresh from the three archives.

    python3 -I compare.py [-q]      exit status 0 only when every DLL is byte-identical (-q: without the segments)

The originals go to a temporary folder, not to ref/.  For each DLL: cmp -s, size, SHA-256, and the number of bytes that
differ in each section (NT) or segment (DOS), and outside of them.  The archives are only read; their hashes are checked."""
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE), str(HERE / 'tools')]
import unpack                                       # noqa: E402
from modules import DOS, NT                         # noqa: E402
from ne import NE                                   # noqa: E402
from pecompare import sections                      # noqa: E402

ARCHIVES = {
    'anxhotel-nt': (unpack.NT['anxhotel-nt'], '22c407fc7c0904a248112ba021dacbc5b6dc49d7d2599ac4a52b629a5b85576e'),
    'anxglob-nt': (unpack.NT['anxglob-nt'], '7ac53d662f99024a9434221022f6938a3fc7f6b66fc8fc7f104566f7e5a8b2d4'),
    'w2hotel-dos': (unpack.DOS, '525801091ba0a76b471708e3822de728085c37ed0b3e62490c6d9ae2cb7cecf7'),
}


def sha(data): return hashlib.sha256(data).hexdigest()


def differ(a, b): return sum(p != q for p, q in zip(a, b)) + abs(len(a) - len(b))


def pieces_nt(path):
    data = path.read_bytes()
    _, found = sections(data)
    return [('headers', data[:min(raw for _, size, raw, _ in found if size)])] + \
           [(name, data[raw:raw + size]) for name, size, raw, _ in found if size]


def pieces_dos(path):
    """The segments with their relocations; the header is what comes before them, the rest what comes after the last one."""
    data, image = path.read_bytes(), NE(path)
    out, end = [], 0
    for n, s in enumerate(image.segs, 1):
        count = sum(r['seg'] == n for r in image.rels)
        rel = data[s['start'] + s['size']:][:2 + 8 * count] if count else b''
        end = max(end, s['start'] + s['size'] + len(rel))
        out.append((f'{n} {"code" if s["code"] else "data"}', data[s['start']:s['start'] + s['size']], rel))
    first = min(s['start'] for s in image.segs if s['size'])
    return [('headers', data[:first])] + out + [('after the segments', data[end:])]


def compare(built, original, pieces, quiet):
    if not built.exists(): print(f'{built.relative_to(HERE)}: not built\n'); return 1
    a, b = built.read_bytes(), original.read_bytes()
    rc = subprocess.run(['cmp', '-s', str(built), str(original)]).returncode
    print(f'{built.relative_to(HERE)}: cmp -s exit {rc}, {"IDENTICAL" if rc == 0 else "DIFFERENT"}, {len(a)} bytes, sha256 {sha(a)}')
    if rc: print(f'  original: {len(b)} bytes, sha256 {sha(b)}')
    if not quiet:
        x, y = pieces(built), pieces(original)
        if len(x) != len(y): print(f'  {len(x)} parts instead of {len(y)}')
        for p, q in zip(x, y):
            line = f'  {q[0]:<20}{len(p[1]):7} /{len(q[1]):7} bytes, {differ(p[1], q[1])} differ'
            if len(q) > 2: line += f'; relocations {len(p[2]):6} /{len(q[2]):6} bytes, {differ(p[2], q[2])} differ'
            print(line)
        print()
    return rc


def main():
    quiet, bad, count = '-q' in sys.argv[1:], 0, 0
    with tempfile.TemporaryDirectory() as tmp:
        for product, (name, digest) in ARCHIVES.items():
            found = sha((unpack.BASE / name).read_bytes())
            print(f'{name}\n  sha256 {found}\n')
            if found != digest: raise SystemExit('this is another archive')
            members = unpack.dos() if product == 'w2hotel-dos' else unpack.nt(product)
            if product == 'w2hotel-dos': work = [(f'{n}.DLL', f'{n}.DL_', pieces_dos) for n in DOS]
            else: work = [(m['dll'], m['dll'], pieces_nt) for m in NT.values() if m['product'] == product]
            for dll, member, pieces in work:
                original = Path(tmp) / f'{product}-{dll}'
                original.write_bytes(next(b for n, b in members.items() if n.lower() == member.lower()))
                bad += bool(compare(HERE / product / 'out' / dll, original, pieces, quiet)); count += 1
    print(f'{count - bad} of {count} DLLs are byte-identical')
    return bool(bad)


if __name__ == '__main__': sys.exit(main())
