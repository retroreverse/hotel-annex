"""fast.py NAME SRC FUNC ADDR < variants (see try.py): compile only, compare register sequences with the original"""
import subprocess,sys,re,difflib,os
from pathlib import Path
H=Path(os.environ.get('RETRO_WORKSPACE', '.')) / 'reconstructions/utilities/hotel-annex'; sys.path[:0]=[str(H),str(H/'tools')]
import nt
from pe import PE
from modules import NT
name,src,func,addr=sys.argv[1:5]; m=NT[name]
ref=next(p for p in (H/m['product']/'ref').iterdir() if p.name.lower()==m['dll'].lower()); A=PE(ref)
RE=re.compile(r'\b(e?[abcd]x|[abcd][lh]|e?[sd]i)\b')
tok=lambda l:(re.sub(r'^j\w+ .*','J',l.split()[0]) if not l.startswith('j') else 'J', tuple(RE.findall(l)))
want=[tok(t) for _,t in A.listing(int(addr,16))]
d=H/m['product']/'src'; s=(d/f'{src}.C').read_text()
a=re.search(r'^'+func+r'\(',s,re.M).start(); a=s.rindex('\n\n',0,a); b=s.index('\n}\n',a)+3; f=s[a:b]
nt.start_wine(); (H/"work").mkdir(exist_ok=True); t=H/"work/VV.C"; best=0
for v in sys.stdin.read().split('\n====\n'):
    g=f; bad=''
    for e in v.split('\n&&&\n'):
        if '\n===\n' not in e: continue
        old,new=e.split('\n===\n'); old=old.strip('\n'); new=new.strip('\n')
        if old not in g: bad+='!! '+old[:50]
        g=g.replace(old,new)
    t.write_text(s[:a]+g+s[b:]); out=t.with_suffix('.ASM'); out.unlink(missing_ok=True)
    try: nt.run(['wine',nt.BC/'BIN/BCC32.EXE',*nt.FLAGS,'-S',*('-I'+nt.win(x) for x in (nt.COMMON,d,H/m['product']/'obj'/name,H/'vendor/inc',nt.BCINC)),'-o'+nt.win(out),nt.win(t)],t.with_suffix('.LOG'),nt.environment())
    except SystemExit as e: print(bad,'ERROR',str(e)[-250:].replace('\n',' ')); continue
    if not out.exists(): print(bad,'ERROR',t.with_suffix('.LOG').read_text()[-200:]); continue
    on=False; L=[]
    for l in out.read_text('latin1').splitlines():
        if re.match(r'_?'+func+r'\s+proc',l): on=True; continue
        if re.match(r'_?'+func+r'\s+endp',l): break
        l=l.strip()
        if on and l and not l.startswith((';','?','align','@')): L.append(tok(re.sub(r'\s+',' ',l)))
    r=difflib.SequenceMatcher(None,want,L,autojunk=False).ratio(); print(bad,f'{r:.4f} {len(want)}/{len(L)}','<-',repr(v[:int(os.environ.get('W','70'))] if os.environ.get('W') else v[-70:]),flush=True)
    if os.environ.get("FRAME"): x=out.read_text("latin1"); x=x[re.search(r"_"+func+r"\s+proc",x).start():]; print(re.findall(r"add\s+esp,-.*|lea\s.*\[ebp-.*",x)[:3],end="")
    if os.environ.get('SHOW') and r<1:
        for op,i,j,k,l2 in difflib.SequenceMatcher(None,want,L,autojunk=False).get_opcodes():
            if op!='equal': print('   ',i,'-',want[i:j],'+',L[k:l2])
