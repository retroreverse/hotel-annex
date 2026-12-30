"""Names of the static functions of a unit, by address of the original.   who.py NAME UNIT.ASM ADDR(first function)"""
import re,sys
from pathlib import Path
from pe import PE
HERE = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(HERE))
from modules import NT
m = NT[sys.argv[1]]; A=PE(next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower()))
n=[x for x in re.findall(r'^_(\w+)\s+proc',open(sys.argv[2],encoding='latin1').read(),re.M)]
S=[s for s,_ in A.functions() if s>=int(sys.argv[3],16)]
print(' '.join(f'{s:x}:{x}' for s,x in zip(S,n)))
