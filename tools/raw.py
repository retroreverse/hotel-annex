"""Raw look at printable runs of the initialised data (hidden: the product).   raw.py DLL LO HI"""
import sys
from pe import PE
p=PE(sys.argv[1]); p.functions()
refs={p.dw(r):r for r in p.rel}
for a in range(int(sys.argv[2],16),int(sys.argv[3],16)):
    if a in refs: print(f'\n{a:x}(by {refs[a]:x}):',end='')
    c=p.b[p.off(a)]; print(chr(c) if 32<=c<127 else f'<{c}>',end='')
print()
