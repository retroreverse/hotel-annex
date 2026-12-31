"""Build one or all of the modules of HOTELeconference 1.09 (W2HOTEL, Worldgroup 2.00 DOS), and compare them.

    python3 dos.py                   clean build of everything: deletes obj/, out/ and ref/ of w2hotel-dos first
    python3 dos.py work NAME...      build and compare only these

Borland C++ 4.52 (BCC, TLINK 7.00) runs in DOSBox Staging, with the import libraries of the Worldgroup 2.00 SDK and the
start-up object of Phar Lap's 286|DOS-Extender SDK.  DATE and TIME set the clock of the emulated machine before each
compilation, to the time that __DATE__ and __TIME__ show in the original.

After the link VERSTAMP (tools/VERSTAMP.C, compiled by the same build) appends the version record with which every Annex
DLL for DOS ends.  Nothing that TLINK wrote is changed; obj/NAME/LINKED.DLL is the file as the linker left it."""
import os, re, shutil, subprocess, sys
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / 'tools')]
from modules import DOS
import genmsg
BASE = HERE / 'w2hotel-dos'
SRC, OBJ, OUT, REF = (BASE / n for n in ('src', 'obj', 'out', 'ref'))
RESEARCH = Path(os.environ.get('RETRO_WORKSPACE', '.')) / 'research'
MOUNTS = {
    'b': RESEARCH / 'dos-ico/toolchain/BC45',           # Borland C++ 4.52
    'p': RESEARCH / 'dos-ico/toolchain/PHAR312',        # Phar Lap 286|DOS-Extender SDK 3.12
    's': RESEARCH / 'wg200-patches/work/base200/src',   # Worldgroup 2.00 SDK: headers
    'l': RESEARCH / 'wg200-patches/toolchain/WG20DLIB', # Worldgroup 2.00 SDK: import libraries
    'm': RESEARCH / 'mbbs-62-td/toolchain/kit/SRC',     # Major BBS 6.2 SDK: DATUTILS.C, older than Worldgroup's
}
FLAGS = '-2 -P-c -d -mh! -h -Tt -O -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0 -w-'
INCLUDE = r'-IC:\;S:\;B:\INCLUDE;P:\INC'
CONF = '[sdl]\noutput=surface\n[dosbox]\nmemsize=32\n[cpu]\ncore=normal\ncpu_cycles=max\n[mixer]\nnosound=true\n'


def crlf(path, lines): path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('cp437'))


def dosbox(folder, command, timeout=120):
    home = folder / 'home'
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', TZ='UTC')
    env.pop('DISPLAY', None); env.pop('WAYLAND_DISPLAY', None)
    for kind in ('config', 'state', 'cache', 'data'):
        (home / kind).mkdir(parents=True, exist_ok=True); env[f'XDG_{kind.upper()}_HOME'] = str(home / kind)
    (home / 'dosbox.conf').write_text(CONF)
    run = ['timeout', str(timeout), 'dosbox-staging', '-conf', str(home / 'dosbox.conf'), '-noprimaryconf']
    for drive, path in MOUNTS.items(): run += ['-c', f'mount {drive} "{path}" -ro']
    run += ['-c', f'mount c "{folder}"', '-c', 'c:', '-c', command, '-c', 'exit']
    with (folder / 'DOSBOX.LOG').open('w') as log:
        rc = subprocess.run(run, env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT).returncode
    shutil.rmtree(home)
    return rc


def versions(path):                     # the __TIME__ strings in a file
    return set(re.findall(rb'\0(\d\d:\d\d:\d\d)\0', path.read_bytes()))


def source(unit):
    """Our source, or else (DATUTILS) Galacticomm's, in the version of the Major BBS 6.2 SDK."""
    return ('.' if (SRC / f'{unit}.C').exists() else 'M:') + f'\\{unit}.C'


def seconds(time): h, m, s = map(int, time.split(':')); return 3600 * h + 60 * m + s


def build(name, extra=''):
    m = DOS[name]; folder = OBJ / name
    shutil.rmtree(folder, ignore_errors=True); folder.mkdir(parents=True); OUT.mkdir(exist_ok=True)
    for f in SRC.iterdir(): crlf(folder / f.name, f.read_text('cp437').splitlines())
    crlf(folder / 'VERSTAMP.C', (HERE / 'tools/VERSTAMP.C').read_text('ascii').splitlines())
    for unit in m.get('messages', []): genmsg.write(REF, unit, folder)
    date, time = m['compiled'].split(); y, mo, d = date.split('-')
    flags = m.get('flags', FLAGS)
    crlf(folder / 'BCC.CFG', [flags + ' ' + extra, INCLUDE]); crlf(folder / 'TURBOC.CFG', ['']); crlf(folder / 'TLINK.CFG', [''])
    crlf(folder / 'MODULE.DEF', ['PROTMODE'])
    crlf(folder / 'LINK.RSP', [r'P:\BC4\LIB\C0PHDLL +', *(u + ' +' for u in m['units'][:-1]), m['units'][-1], name, f'{name} {m.get("link", "/m")}',
                               r'P:\BC4\LIB\PHAPI ' + m.get('libs', r'L:\GALIMP L:\GSBLIMP') + ' /Twd /s /n', 'MODULE'])
    for late in (0, 1, 0, 1):           # the emulated clock counts ticks, so it can show the second before the one it was set to
        clock = '%02d:%02d:%02d' % tuple(divmod(seconds(time) + late, 3600)[:1] + divmod((seconds(time) + late) % 3600, 60))
        lines = ['@echo off', r'set PATH=B:\BIN']
        for unit in m['units']:
            lines += [f'date {mo}/{d}/{y}', f'time {clock}', f'BCC @BCC.CFG {source(unit)} > {unit}.LOG', 'if errorlevel 1 goto end']
        lines += ['TLINK @LINK.RSP > LINK.LOG', 'if errorlevel 1 goto end', f'copy {name}.DLL LINKED.DLL > nul',
                  r'BCC -ms -w -IB:\INCLUDE -LB:\LIB VERSTAMP.C > VERSTAMP.LOG', 'if errorlevel 1 goto end',
                  f'VERSTAMP {name}.DLL >> VERSTAMP.LOG', 'if errorlevel 1 goto end', 'echo ok > DONE', ':end']
        crlf(folder / 'BUILD.BAT', lines)
        (folder / 'DONE').unlink(missing_ok=True)
        code = dosbox(folder, 'call BUILD.BAT')
        if code or not (folder / 'DONE').exists(): break
        if versions(folder / f'{name}.DLL') <= {time.encode()}: break
    text = ''.join(p.read_text('cp437') for p in sorted(folder.glob('*.LOG')) if p.name != 'DOSBOX.LOG')
    for line in text.splitlines():
        if re.match(r'(Error|Fatal|Undefined|Warning)', line) and 'No stack' not in line: print('   ', line)
    if code or not (folder / 'DONE').exists(): raise SystemExit(f'{name}: build failed (dosbox exit {code}); see {folder}')
    shutil.copy(folder / f'{name}.DLL', OUT / f'{name}.DLL')
    return OUT / f'{name}.DLL'


def reference(name): return REF / f'{name}.DL_'


def report(name):
    import necompare
    return necompare.compare(OUT / f'{name}.DLL', reference(name))


def main():
    if sys.argv[1:2] == ['work']:
        bad = 0
        for name in sys.argv[2:]: build(name); bad += bool(report(name))
        return bool(bad)
    for d in (OBJ, OUT, REF): shutil.rmtree(d, ignore_errors=True)
    subprocess.run([sys.executable, '-I', str(HERE / 'tools/unpack.py'), 'w2hotel-dos'], check=True)
    bad = 0
    for name in DOS: build(name); bad += bool(report(name))
    print('ALL IDENTICAL' if not bad else f'{bad} DIFFERENT')
    return bool(bad)


if __name__ == '__main__': sys.exit(main())
