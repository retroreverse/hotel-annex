"""cmpu.py NAME UNIT ADDR [FUNC [limit]]: compile a unit to assembler, compare all functions, in order, with those of the original from ADDR on"""
import subprocess,sys,re,difflib,os
from pathlib import Path
H=Path(os.environ.get('RETRO_WORKSPACE', '.')) / 'reconstructions/utilities/hotel-annex'; sys.path[:0]=[str(H),str(H/'tools')]
import nt
from pe import PE
from modules import NT
name,unit,addr=sys.argv[1:4]; only=sys.argv[4] if len(sys.argv)>4 else ''
m=NT[name]; ref=next(p for p in (H/m['product']/'ref').iterdir() if p.name.lower()==m['dll'].lower()); A=PE(ref)
RE=re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i)\b')
def tok(l):
    if l.startswith('j'): return ('J',)
    if l.startswith('rep'): return ('rep',)
    op=l.split()[0]; op={'jmp':'J'}.get(op,op)
    c=re.findall(r'(?<![\w.$@])-?(?:0x[0-9a-f]+|\d+)\b(?!\")',re.sub(r'"(?:[^"\\]|\\.)*"','',re.sub(r'[df][0-9a-f]{6}','',l)))
    return (op,)+tuple(RE.findall(l))
d=H/m['product']/'src'; obj=H/m['product']/'obj'/name; obj.mkdir(parents=True,exist_ok=True)
import genmsg
for u in m.get('messages',[]): genmsg.write(H/m['product']/'ref',u,obj)
nt.start_wine(); out=Path(os.environ.get('T','/tmp'))/f'{unit}.ASM'; out.unlink(missing_ok=True); log=out.with_suffix('.LOG')
try: nt.run(['wine',nt.BC/'BIN/BCC32.EXE',*nt.FLAGS,'-S',*('-I'+nt.win(x) for x in (d,nt.COMMON,obj,H/'vendor/inc',nt.BCINC)),'-o'+nt.win(out),nt.win(d/f'{unit}.C')],log,nt.environment())
except SystemExit as e: print(str(e)[-3000:]); sys.exit()
F=[]; cur=None
for l in out.read_text('latin1').splitlines():
    x=re.match(r'(\S+)\s+proc',l)
    if x: cur=[]; F.append((x[1],cur)); continue
    if re.match(r'\S+\s+endp',l): cur=None; continue
    l=l.strip()
    if cur is not None and l and not l.startswith((';','?','align','@','db','dd','dw')): cur.append(re.sub(r'\s+',' ',l))
S=[s for s,_ in A.functions() if s>=int(addr,16)]
bad=0
for (n,L),s in zip(F,S):
    if only and n.strip('_')!=only and hex(s)[2:]!=only: continue
    if s in A.secret(): continue
    W=[t for _,t in A.listing(s)]; W=[w for w in W if not w.startswith('switch') ] if 0 else W
    x,y=[tok(t) for t in W],[tok(t) for t in L]
    r=difflib.SequenceMatcher(None,x,y,autojunk=False)
    if x==y and not only: continue
    bad+=1; print(f'{s:x} {n:<24}{r.ratio():.4f} {len(x)}/{len(y)}')
    if only:
        lim=int(sys.argv[5]) if len(sys.argv)>5 else 12
        for op,i,j,k,l in r.get_opcodes():
            if op!='equal':
                lim-=1
                if lim<0: break
                print(f'@{i}'); [print('   -',t) for t in W[max(0,i-2):j]]; [print('   +',t) for t in L[max(0,k-2):l]]
print(len(F),'functions,',bad,'differ')
