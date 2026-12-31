#!/usr/bin/env python3
"""Build and byte-exact verify all 16 HOTELeconference 2.00 NT & ANNEX Globals 1.04 NT DLLs.

Usage:
    python3 build.py                        # clean build & verify all 16 NT DLLs
    python3 build.py --module anxhotel      # build & verify one module (or comma-separated list)
    python3 build.py --keep-wine            # reuse existing private .wine prefix
    python3 build.py --no-verify            # build only (requires --ref-hotel/--ref-glob for .MSG headers)

Environment overrides (portable, no hardcoded local paths):
    RETRO_WORKSPACE   Base workspace containing research/nt-gsbl/toolchain/BC5, etc. (default: '.')
    BC5_DIR           Borland C++ 5.0 root (default: $RETRO_WORKSPACE/research/nt-gsbl/toolchain/BC5)
    WG3_LIB           Worldgroup 3.x NT SDK .lib dir (default: $RETRO_WORKSPACE/research/elwynor-rebuilds/ezeglobs/build/nt-sdk)
    FAKETIME_LIB      Path to libfaketime.so.1 (default: $RETRO_WORKSPACE/research/elwynor-rebuilds/ezedmpst/classic/EZEDMPST/libfaketime.so.1)
    REF_HOTEL_DIR     Reference directory with HOTELeconference 2.00 NT DLLs & .MSG files
    REF_GLOB_DIR      Reference directory with ANNEX Globals 1.04 NT DLLs & .MSG files
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SRC_ROOT = ROOT.parent
COMMON = ROOT.parent / 'common'
VENDOR_INC = ROOT.parent / 'vendor/inc'
PREFIX = ROOT / '.wine'
OBJ_ROOT = ROOT / 'obj'
OUT_ROOT = ROOT / 'out'

FLAGS = '-c -w -w-pro -w-sig -w-par -w-aus -3 -a8 -WM -D_RTLDLL -DGCWINNT -d -K -k-'.split()
LIBS = ['cw32mti', 'import32', 'wgserver', 'galgsbl']
SUPPORT = ['ANXLOALK', 'ANXGFLNK', 'HOTLINK', 'ANXACT', 'NOREG']
OWNCODE = SUPPORT[:-1]
GLOBALS = ['ANXLOALK', 'ANXGFLNK', 'ANXACT']


def _addon(name, compiled, linked, **more):
    base = dict(
        product='anxhotel',
        dll=f'{name}.DLL',
        units=SUPPORT + [name.upper()],
        messages=[name.upper()],
        compiled='1998-06-12 ' + compiled,
        linked='1998-06-12 ' + linked,
        libs=LIBS,
    )
    base.update(more)
    return base


def _product(name, compiled, linked, **more):
    more.setdefault('units', OWNCODE + [name.upper()])
    return _addon(name, compiled, linked, **more)


def _globs(name, compiled, linked, **more):
    base = dict(
        product='anxglob',
        dll=f'{name}.DLL',
        units=[name.upper()] + GLOBALS,
        messages=[name.upper()],
        compiled=compiled,
        linked=linked,
        libs=LIBS + ['galalias'],
    )
    base.update(more)
    return base


MODULES = {
    'anxglfix': dict(
        product='anxhotel',
        dll='anxglfix.DLL',
        units=['ANXGLFIX', 'THUNK'],
        compiled='1998-03-22 16:36:26',
        linked='1998-03-22 16:36:32',
        libs=['cw32mti', 'import32', 'wgserver'],
    ),
    'anxhdice': _addon('anxhdice', '13:15:40', '13:15:42'),
    'anxhfolo': _addon('anxhfolo', '13:17:10', '13:17:12'),
    'anxh8bal': _addon('anxh8bal', '13:16:03', '13:16:06'),
    'anxhyaht': _product('anxhyaht', '13:18:34', '13:18:36'),
    'anxhsbox': _addon('anxhsbox', '13:17:30', '13:17:32'),
    'anxhonel': _addon('anxhonel', '13:32:36', '13:32:38'),
    'anxhsoli': _product('anxhsoli', '13:31:20', '13:31:22'),
    'anxhgraf': _product('anxhgraf', '13:23:02', '13:23:04'),
    'anxhacts': _product('anxhacts', '13:30:16', '13:30:18', units=OWNCODE + ['ANXHACTS', 'ANXFE2']),
    'anxfed2': _addon(
        'anxfed2',
        '13:09:19',
        '13:09:26',
        units=['ANXFED2', 'ANXLOALK', 'ANXGFLNK', 'ANXACT', 'ANXKEY'],
        libs=LIBS + ['galme'],
    ),
    'anxhotel': _addon(
        'anxhotel',
        '13:53:12',
        '13:53:16',
        units=['ANXLOALK', 'ANXGFLNK', 'ANXACT', 'ANXFE2', 'ANXHOTEL', 'ANXHEDIT', 'ANXHAPI'],
    ),
    'glfix': dict(
        product='anxglob',
        dll='anxglfix.DLL',
        units=['ANXGLFIX', 'THUNK'],
        compiled='1998-03-22 16:36:26',
        linked='1998-03-22 16:36:32',
        libs=['cw32mti', 'import32', 'wgserver'],
    ),
    'anxteleg': _globs('anxteleg', '1998-05-08 14:29:18', '1998-05-08 14:29:20', libs=LIBS),
    'anxunote': _globs('anxunote', '1998-04-12 03:37:25', '1998-04-12 03:37:28', libs=LIBS),
    'anxglob': _globs(
        'anxglob',
        '1999-01-19 18:16:05',
        '1999-01-19 18:16:08',
        units=['ANXGLOB', 'ANXLOALK', 'ANXGENLK', 'ANXACT'],
    ),
}


def win(path: Path) -> str:
    return 'Z:' + str(path).replace('/', '\\')


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def msg_entries(text: str):
    out, pos = [], 0
    while (start := text.find('{', pos)) >= 0:
        end = start + 1
        while text[end] != '}':
            end += 2 if text[end] == '~' else 1
        match = re.search(r'(?m)^[ \t]*([A-Z][A-Z0-9_]*)[ \t]*$', text[pos:start])
        if match:
            out.append(match.group(1))
        pos = end + 1
    return [n for n in out if n != 'LANGUAGE']


def write_msg_header(ref_dir: Path, unit: str, out_dir: Path):
    msg = next(
        (p for p in ref_dir.iterdir() if p.name.upper() == f'{unit}.MSG'),
        None,
    )
    if msg is None:
        raise SystemExit(f'Missing {unit}.MSG in {ref_dir}')
    rows = msg_entries(msg.read_bytes().decode('latin1'))
    (out_dir / f'{unit}.H').write_text(
        ''.join(f'#define {n:<10}{i}\n' for i, n in enumerate(rows)),
        newline='\r\n',
    )


def wine_env(faketime_lib: Path, fake: str | None = None) -> dict:
    env = dict(
        os.environ,
        DISPLAY='',
        WAYLAND_DISPLAY='',
        WINEDEBUG='-all',
        WINEPREFIX=str(PREFIX),
        TZ='UTC',
        WINEDLLOVERRIDES='winemenubuilder.exe=d;mscoree=;mshtml=',
    )
    if fake:
        env.update(
            LD_PRELOAD=str(faketime_lib),
            FAKETIME=fake,
            FAKETIME_DONT_FAKE_MONOTONIC='1',
        )
    return env


def run_tool(cmd, log: Path, env: dict):
    with log.open('wb') as out:
        rc = subprocess.run(
            [str(c) for c in cmd],
            cwd=ROOT,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=out,
            stderr=subprocess.STDOUT,
            timeout=120,
        ).returncode
    text = log.read_bytes().decode('latin1')
    if rc or re.search(r'^\s*(Error|Fatal)', text, re.M):
        lines = [l for l in text.splitlines() if re.match(r'\s*(Error|Fatal|Invalid|\*\*\*)', l)]
        raise SystemExit(f'{log.name}: exit {rc}\n' + '\n'.join(lines)[:4000])


def stop_wine(faketime_lib: Path):
    if PREFIX.exists():
        env = wine_env(faketime_lib)
        subprocess.run(['wineserver', '-k'], env=env, stderr=subprocess.DEVNULL)
        subprocess.run(['wineserver', '-w'], env=env, stderr=subprocess.DEVNULL, timeout=60)


def start_wine(faketime_lib: Path):
    if not (PREFIX / 'system.reg').exists():
        PREFIX.mkdir(parents=True, exist_ok=True)
        OUT_ROOT.mkdir(parents=True, exist_ok=True)
        run_tool(['wineboot', '-u'], OUT_ROOT / 'WINEBOOT.LOG', wine_env(faketime_lib))


def find_source(product: str, unit: str) -> Path:
    for folder in (SRC_ROOT / f'{product}-nt' / 'src', COMMON):
        for candidate in folder.glob('*.C'):
            if candidate.stem == unit:
                return candidate
    raise SystemExit(f'Missing source unit {unit}.C for {product}')


def build_module(name: str, cfg: dict, bc: Path, wg3_lib: Path, faketime_lib: Path, ref_dirs: dict) -> Path:
    product = cfg['product']
    obj = OBJ_ROOT / product / name
    out = OUT_ROOT / product
    obj.mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)

    ref_dir = ref_dirs[product]
    for unit in cfg.get('messages', []):
        write_msg_header(ref_dir, unit, obj)

    objects = [bc / 'LIB/C0D32.OBJ']
    bc_inc = bc / 'INCLUDE'
    for unit in cfg['units']:
        src = find_source(product, unit)
        cmd = [
            'wine',
            bc / 'BIN/BCC32.EXE',
            *cfg.get('flags', FLAGS),
            '-I' + win(src.parent),
            '-I' + win(COMMON),
            '-I' + win(obj),
            '-I' + win(VENDOR_INC),
            '-I' + win(bc_inc),
            '-o' + win(obj / f'{unit}.OBJ'),
            win(src),
        ]
        run_tool(cmd, obj / f'{unit}.LOG', wine_env(faketime_lib, cfg['compiled']))
        objects.append(obj / f'{unit}.OBJ')

    libs = {
        'cw32mti': bc / 'LIB/CW32MTI.LIB',
        'import32': bc / 'LIB/IMPORT32.LIB',
    }
    for lib_name in cfg['libs']:
        def_path = COMMON / f'{lib_name.upper()}.DEF'
        if def_path.exists():
            out_lib = obj / f'{lib_name.upper()}.LIB'
            run_tool(
                ['wine', bc / 'BIN/IMPLIB.EXE', win(out_lib), win(def_path)],
                obj / f'{lib_name.upper()}.LOG',
                wine_env(faketime_lib, cfg['compiled']),
            )
            libs[lib_name] = out_lib

    libraries = [libs.get(l, wg3_lib / f'{l}.lib') for l in cfg['libs']]
    dll = out / cfg['dll']
    rsp = obj / 'LINK.RSP'
    rsp.write_text(
        '-Tpd -ap -c -m -V3.10 '
        + ' +\n'.join(map(win, objects))
        + f',{win(dll)},{win(obj / (name + ".MAP"))},+\n'
        + ' +\n'.join(map(win, libraries))
        + '\n'
    )
    run_tool(['wine', bc / 'BIN/TLINK32.EXE', '@' + win(rsp)], obj / 'LINK.LOG', wine_env(faketime_lib, cfg['linked']))
    return dll


def verify_dll(name: str, built: Path, ref_dir: Path) -> bool:
    ref = next((p for p in ref_dir.iterdir() if p.name.lower() == built.name.lower()), None)
    if ref is None:
        print(f'MISSING REF {name}: {built.name} not found in {ref_dir}')
        return False
    rc = subprocess.run(['cmp', '-s', str(built), str(ref)]).returncode
    size = built.stat().st_size
    digest = sha256_file(built)
    status = 'IDENTICAL (Tier 1)' if rc == 0 else 'DIFFERENT'
    print(f'{name:<10} {built.name:<14} {size:>7} B  cmp={rc}  {status}  sha256={digest}')
    if rc != 0:
        print(f'  ref:     {ref.name:<14} {ref.stat().st_size:>7} B  sha256={sha256_file(ref)}')
    return rc == 0


def main() -> int:
    ap = argparse.ArgumentParser(description='Build and byte-exact verify HOTELeconference & ANNEX Globals NT DLLs')
    ap.add_argument('--module', help='Comma-separated list of module names to build (default: all 16)')
    ap.add_argument('--keep-wine', action='store_true', help='Reuse existing private .wine prefix')
    ap.add_argument('--no-verify', action='store_true', help='Skip cmp -s comparison against reference DLLs')
    ap.add_argument('--ref-hotel', default=os.environ.get('REF_HOTEL_DIR', 'ref/anxhotel'))
    ap.add_argument('--ref-glob', default=os.environ.get('REF_GLOB_DIR', 'ref/anxglob'))
    args = ap.parse_args()

    workspace = Path(os.environ.get('RETRO_WORKSPACE', '.')).resolve()
    bc = Path(os.environ.get('BC5_DIR', workspace / 'research/nt-gsbl/toolchain/BC5')).resolve()
    wg3_lib = Path(os.environ.get('WG3_LIB', os.environ.get('WG3_SDK', workspace / 'research/elwynor-rebuilds/ezeglobs/build/nt-sdk'))).resolve()
    faketime_lib = Path(
        os.environ.get('FAKETIME_LIB', workspace / 'research/elwynor-rebuilds/ezedmpst/classic/EZEDMPST/libfaketime.so.1')
    ).resolve()
    ref_dirs = {
        'anxhotel': Path(args.ref_hotel).resolve(),
        'anxglob': Path(args.ref_glob).resolve(),
    }

    selected = list(MODULES.keys()) if not args.module else [m.strip() for m in args.module.split(',') if m.strip()]
    for m in selected:
        if m not in MODULES:
            raise SystemExit(f'Unknown module {m!r}. Valid: {", ".join(MODULES)}')

    if not args.keep_wine:
        stop_wine(faketime_lib)
        shutil.rmtree(PREFIX, ignore_errors=True)
    shutil.rmtree(OBJ_ROOT, ignore_errors=True)
    shutil.rmtree(OUT_ROOT, ignore_errors=True)

    start_wine(faketime_lib)
    failed = 0
    try:
        for name in selected:
            cfg = MODULES[name]
            dll = build_module(name, cfg, bc, wg3_lib, faketime_lib, ref_dirs)
            if not args.no_verify:
                if not verify_dll(name, dll, ref_dirs[cfg['product']]):
                    failed += 1
            else:
                print(f'BUILT {name:<10} {dll.name:<14} {dll.stat().st_size:>7} B  sha256={sha256_file(dll)}')
    finally:
        if not args.keep_wine:
            stop_wine(faketime_lib)

    if not args.no_verify:
        passed = len(selected) - failed
        print(f'\nSummary: {passed}/{len(selected)} NT DLLs byte-identical (cmp -s exit 0)')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
