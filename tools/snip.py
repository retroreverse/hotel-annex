"""Compile a snippet with -S and print the code of each function.   snip.py file.C [flags]"""
import re, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import nt
src = Path(sys.argv[1]).resolve(); out = src.with_suffix('.ASM')
nt.start_wine()
w = nt.run(['wine', nt.BC / 'BIN/BCC32.EXE', *nt.FLAGS, *sys.argv[2:], '-S', *('-I' + nt.win(d) for d in (nt.COMMON, nt.HERE / 'anxhotel-nt/src', nt.HERE / 'vendor/inc', nt.BCINC)), '-o' + nt.win(out), nt.win(src)], src.with_suffix('.LOG'), nt.environment())
on = False
for l in out.read_text('latin1').splitlines():
    if re.match(r'_?\S+\s+proc', l): on = True; print(l.split()[0] + ':'); continue
    if re.match(r'_?\S+\s+endp', l): on = False
    if on and not l.lstrip().startswith((';', '?debug', 'align')) and l.strip(): print('  ', re.sub(r'\s+', ' ', l.replace('dword ptr ', '')).strip())
