"""Build one or all of the NT modules, and compare them with the originals.

    python3 nt.py                    clean build of everything: deletes obj/, out/, ref/ and .wine/ first
    python3 nt.py work NAME [flags]  compile and link one module, keeping the Wine prefix (for work on the sources)

Borland C++ 5.0 (BCC32, TLINK32) runs under Wine in the private prefix .wine/ of this folder.  libfaketime holds the
clock: the compiler's at the time that __DATE__ and __TIME__ show in the original, the linker's at the time in the PE
header.  Nothing is changed after the link."""
import os, re, shutil, subprocess, sys, time
from hashlib import sha256
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / 'tools')]
from modules import NT
PREFIX, COMMON = HERE / '.wine', HERE / 'common'
DEDOS = Path(os.environ.get('RETRO_WORKSPACE', '.'))
BC = DEDOS / 'research/nt-gsbl/toolchain/BC5'
BCINC = DEDOS / 'research/nt-gsbl/toolchain/BC5/INCLUDE'
FAKETIME = DEDOS / 'research/elwynor-rebuilds/ezedmpst/classic/EZEDMPST/libfaketime.so.1'
FLAGS = '-c -w -w-pro -w-sig -w-par -w-aus -3 -a8 -WM -D_RTLDLL -DGCWINNT -d -K -k-'.split()

def win(p): return 'Z:' + str(p).replace('/', '\\')

def environment(fake=None):
    env = dict(os.environ, DISPLAY='', WAYLAND_DISPLAY='', WINEDEBUG='-all', WINEPREFIX=str(PREFIX), TZ='UTC',
               WINEDLLOVERRIDES='winemenubuilder.exe=d;mscoree=;mshtml=')
    if fake: env.update(LD_PRELOAD=str(FAKETIME), FAKETIME=fake, FAKETIME_DONT_FAKE_MONOTONIC='1')
    return env

def run(command, log, env, cwd=HERE):
    with log.open('wb') as out:
        rc = subprocess.run([str(c) for c in command], cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=out,
                            stderr=subprocess.STDOUT, timeout=60).returncode
    text = log.read_bytes().decode('latin1')
    if rc or re.search(r'^\s*(Error|Fatal)', text, re.M):
        raise SystemExit(f'{log.name}: exit {rc}\n' + '\n'.join(l for l in text.splitlines() if re.match(r'\s*(Error|Fatal|Invalid|\*\*\*)', l))[:4000])
    return [l.strip() for l in text.splitlines() if l.startswith('Warning')]

def stop_wine():
    env = environment()
    if PREFIX.exists():
        subprocess.run(['wineserver', '-k'], env=env, stderr=subprocess.DEVNULL)
        subprocess.run(['wineserver', '-w'], env=env, stderr=subprocess.DEVNULL, timeout=60)

def start_wine():
    if not (PREFIX / 'system.reg').exists():
        PREFIX.mkdir(exist_ok=True); (HERE / 'out').mkdir(exist_ok=True)
        run(['wineboot', '-u'], HERE / 'out/WINEBOOT.LOG', environment())

def source(product, unit):
    for d in (HERE / product / 'src', COMMON):
        for p in d.glob('*.C'):
            if p.stem == unit: return p
    raise SystemExit(f'no source for {unit}')

def build(name, extra=()):
    m = NT[name]; obj, out = HERE / m['product'] / 'obj' / name, HERE / m['product'] / 'out'
    obj.mkdir(parents=True, exist_ok=True); out.mkdir(exist_ok=True)
    import genmsg
    for unit in m.get('messages', []): genmsg.write(HERE / m['product'] / 'ref', unit, obj)
    objects = [BC / 'LIB/C0D32.OBJ']
    failed = ''
    for unit in m['units']:
        unit, _, at = unit.partition('@'); src = source(m['product'], unit)
        try: w = run(['wine', BC / 'BIN/BCC32.EXE', *m.get('flags', FLAGS), *extra, *('-I' + win(d) for d in (src.parent, COMMON, obj, HERE / 'vendor/inc', BCINC)),
                 *m.get('defines', []), '-o' + win(obj / f'{unit}.OBJ'), win(src)], obj / f'{unit}.LOG', environment(at.replace('_', ' ') or m['compiled']))
        except SystemExit as e: failed += str(e) + '\n'; continue
        for l in w: print('   ', l.replace(win(HERE), ''))
        objects.append(obj / f'{unit}.OBJ')
    if failed: raise SystemExit(failed.replace(win(HERE), ''))
    libs = {'cw32mti': BC / 'LIB/CW32MTI.LIB', 'import32': BC / 'LIB/IMPORT32.LIB'}
    for l in m['libs']:                        # import libraries of other modules: from their names
        d = COMMON / f'{l.upper()}.DEF'
        if d.exists(): libs[l] = obj / f'{l.upper()}.LIB'; run(['wine', BC / 'BIN/IMPLIB.EXE', win(libs[l]), win(d)], obj / f'{l.upper()}.LOG', environment(m['compiled']))
    libraries = [libs.get(l, Path(os.environ.get('WG3_LIB', os.environ.get('WG3_SDK', str(HERE / 'vendor/lib')))) / f'{l}.lib') for l in m['libs']]
    dll = out / m['dll']
    (obj / 'LINK.RSP').write_text(f'{m.get("link", "-Tpd -ap -c -m -V3.10")} ' + ' +\n'.join(map(win, objects)) + f',{win(dll)},{win(obj / (name + ".MAP"))},+\n' + ' +\n'.join(map(win, libraries)) + '\n')
    run(['wine', BC / 'BIN/TLINK32.EXE', '@' + win(obj / 'LINK.RSP')], obj / 'LINK.LOG', environment(m['linked']))
    return dll

def report(name):
    import pecompare
    m = NT[name]; ref = next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())
    return pecompare.compare(HERE / m['product'] / 'out' / m['dll'], ref)

def main():
    if sys.argv[1:2] == ['work']:
        start_wine(); build(sys.argv[2], sys.argv[3:]); return report(sys.argv[2])
    stop_wine()
    shutil.rmtree(PREFIX, ignore_errors=True)
    for product in ('anxhotel-nt', 'anxglob-nt'):
        for d in ('obj', 'out', 'ref'): shutil.rmtree(HERE / product / d, ignore_errors=True)
        subprocess.run([sys.executable, '-I', str(HERE / 'tools/unpack.py'), product], check=True)
    start_wine(); bad = 0
    try:
        for name in NT:
            build(name); bad += bool(report(name))
    finally: stop_wine()
    print('ALL IDENTICAL' if not bad else f'{bad} DIFFERENT')
    return bool(bad)

if __name__ == '__main__': sys.exit(main())
