"""Compile a scrap of C to assembler with the flags of the modules: lab.py < file.c   (output: code only)"""
import sys,re,subprocess
from pathlib import Path
H=Path(__file__).resolve().parent.parent; sys.path[:0]=[str(H)]
import nt
W=H/'work'; W.mkdir(exist_ok=True); c=W/'LAB.C'; c.write_text(sys.stdin.read()); o=W/'LAB.ASM'; o.unlink(missing_ok=True); nt.start_wine()
nt.run(['wine',nt.BC/'BIN/BCC32.EXE',*nt.FLAGS,*sys.argv[1:],'-S',*('-I'+nt.win(x) for x in (H/'anxhotel-nt/src',nt.COMMON,H/'anxhotel-nt/obj/anxhotel',H/'vendor/inc',nt.BCINC)),'-o'+nt.win(o),nt.win(c)],W/'LAB.LOG',nt.environment())
for l in o.read_text('latin1').splitlines():
    if re.match(r'\s*(;|\?debug|align|@\d+:?$|$)',l): continue
    if 'segment' in l or 'ends' in l or 'group' in l or 'assume' in l: continue
    print(l.expandtabs(6)) if re.search(r'proc|endp|\t',l) else None
