#!/usr/bin/env python3
"""Full clean rebuild of all 26 DLLs, then the comparison with fresh copies from the archives.

    python3 build.py           exit status 0 only when every DLL is byte-identical

Deletes .wine/ and every obj/, out/ and ref/ first, so that nothing is left from an earlier build.  nt.py builds the
modules for Worldgroup NT, dos.py those for Worldgroup DOS; compare.py has the last word."""
import hashlib
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def check_vendor():
    """The SDK's headers and import libraries must be the ones that the match was made with."""
    found = {p.name: p for d in ('inc', 'lib') for p in (HERE / 'vendor' / d).iterdir()}
    for line in (HERE / 'vendor/SHA256SUMS').read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        if hashlib.sha256(found[Path(name).name].read_bytes()).hexdigest() != digest:
            raise SystemExit(f'vendor: {name} has changed')


def main():
    check_vendor()
    failed = [s for s in ('nt.py', 'dos.py') if subprocess.run([sys.executable, str(HERE / s)]).returncode]
    print(flush=True)
    if subprocess.run([sys.executable, '-I', str(HERE / 'compare.py')]).returncode: failed.append('compare.py')
    print('failed: ' + ', '.join(failed) if failed else 'build.py: everything was rebuilt and is identical')
    return bool(failed)


if __name__ == '__main__': sys.exit(main())
