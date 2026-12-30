"""Linear disassembly of a range of both files, differences only.   lin.py NAME LO HI(original) [shift of the built one]"""
import sys,difflib
from pathlib import Path
from pe import PE
from capstone import *
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
m = NT[sys.argv[1]]; A = PE(next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())); B = PE(HERE / m['product'] / 'out' / m['dll'])
lo,hi=int(sys.argv[2],16),int(sys.argv[3],16); md=Cs(CS_ARCH_X86,CS_MODE_32)
def L(p): return [f'{i.mnemonic} '+(f'+{int(i.op_str,16)-lo:x}' if i.mnemonic[0]=='j' and i.op_str[:2]=='0x' else i.op_str) for i in md.disasm(p.b[p.off(lo):p.off(hi)],lo)]
x,y=L(A),L(B)
for t in difflib.unified_diff(x,y,lineterm='',n=4): print(t)
