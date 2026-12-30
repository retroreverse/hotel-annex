"""Function by function difference of a built PE module and the original (needs capstone).
    fd.py NAME            the functions that differ, and data addresses that do not correspond
    fd.py NAME ADDR...    the instructions that differ, by the original's address   (-a: whole)
    fd.py NAME first [n]  the first n (3) functions that differ"""
import difflib, re, sys
from pathlib import Path
from capstone.x86 import X86_OP_IMM
from pe import PE
HERE = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(HERE))
from modules import NT

def seq(p, s, idx, dmap):
    p.functions(); vis = p._vis[s]; out = []; hide = s in p.secret()
    for a in sorted(vis):
        i = vis[a]; t = f'{i.mnemonic} {i.op_str}'.replace('dword ptr ', ''); refs = []
        for r in range(a, a + i.size):
            if r in p.rel:
                v = p.dw(r)
                if v in p.imp: nm = '&' + p.imp[v][1]
                elif v in p.thunk: nm = p.thunk[v]
                elif p.incode(v): nm = f'F{idx.get(v, "?")}' if v in idx else 'TAB' if v in getattr(p, 'tab', {}) else 'CODE'
                else:
                    y = p.sym(v); nm = y[y.index('"'):] if y and '"' in y else 'D'
                    refs.append(v)
                t = t.replace(hex(v), nm)
        if i.mnemonic == 'call' and i.operands[0].type == X86_OP_IMM:
            v = i.operands[0].imm; t = 'call ' + (p.thunk.get(v) or f'F{idx.get(v, hex(v))}')
        elif i.mnemonic.startswith('j') and i.operands[0].type == X86_OP_IMM: t = f'{i.mnemonic} +{i.operands[0].imm - s:x}'
        k = t
        if hide and i.mnemonic[0] != 'j': k = re.sub(r'(?<!ebp - )(?<!ebp \+ )0x[0-9a-f]{2,}|(?<=, )\d\d+', 'K', t)
        if hide and len(vis) < 20 and i.mnemonic not in ('push', 'pop', 'ret'): k = f'(hidden {i.size})'
        out.append((k, refs, a - s, i.size, t))
    return out

def main():
    name = sys.argv[1]; m = NT[name]; args = [a for a in sys.argv[2:] if a != '-a']
    ref = next(p for p in (HERE / m['product'] / 'ref').iterdir() if p.name.lower() == m['dll'].lower())
    A, B = PE(ref), PE(HERE / m['product'] / 'out' / m['dll'])
    fa, fb = [s for s, _ in A.functions()], [s for s, _ in B.functions()]
    # align by size sequences / export names
    ka = [A.exp.get(s) or len(A._vis[s]) for s in fa]; kb = [B.exp.get(s) or len(B._vis[s]) for s in fb]
    pairs = []
    sm = difflib.SequenceMatcher(None, ka, kb, autojunk=False)
    if len(fa) == len(fb): pairs = list(zip(fa, fb))
    else:
        for op, i, j, k, l in sm.get_opcodes():
            if op == 'equal': pairs += list(zip(fa[i:j], fb[k:l]))
            else:
                n = min(j - i, l - k); pairs += list(zip(fa[i:i + n], fb[k:k + n]))
                for x in fa[i + n:j]: print(f'only in original: {x:x} {A.exp.get(x, "")}')
                for x in fb[k + n:l]: print(f'only in built: {x:x} {B.exp.get(x, "")}')
    print(f'functions {len(fa)}/{len(fb)}')
    ia = {a: n for n, (a, b) in enumerate(pairs)}; ib = {b: n for n, (a, b) in enumerate(pairs)}
    dm = {}; bad = 0; shown = 0; badlist = []
    nm = {}
    nf = HERE / 'names' / (name + '.txt')
    if nf.exists(): nm = {int(l.split()[0], 16): l.split()[1] for l in nf.read_text().splitlines() if l.strip()}
    for a, b in pairs:
        x, y = seq(A, a, ia, dm), seq(B, b, ib, dm)
        tx, ty = [t[0] for t in x], [t[0] for t in y]
        if tx == ty:
            if [t[4] for t in x] != [t[4] for t in y]: print(f'{a:x}: constants of the activation check differ')
            for (t, r, o, _, _), (_, q, _, _, _) in zip(x, y):
                for v, w in zip(r, q):
                    if dm.setdefault(v, (w, a))[0] != w: badlist.append((a, o, v, w, dm[v][0]))
            continue
        bad += 1; ratio = difflib.SequenceMatcher(None, tx, ty, autojunk=False).ratio()
        want = f'{a:x}' in args or (args[:1] == ['first'] and bad <= int((args + ['3'])[1]))
        if not args or want: print(f'{a:x}/{b:x} {A.exp.get(a) or nm.get(a, "")}  {len(tx)}/{len(ty)}  {ratio:.3f}')
        if want:
            nl = 0
            nj = lambda L: [re.sub(r'^(j\w+) \+.*', r'\1', t) for t in L]
            jx, jy = nj(tx), nj(ty)
            if jx == jy:
                for u, v, w in zip(tx, ty, x):
                    if u != v: print(f'  @+{w[2]:x} {u}  /  {v}')
            for op, i, j, k, l in difflib.SequenceMatcher(None, jx, jy, autojunk=False).get_opcodes():
                if op == 'equal': 
                    if '-a' in sys.argv:
                        for t in tx[i:j]: print('    ', t)
                    continue
                nl += j - i + l - k + 1
                if nl > 60: print('   ...'); break
                print(f'  @+{x[i][2] if i < len(x) else 0:x}', ' (after: ' + (tx[i - 1] if i else '') + ')')
                for t in tx[i:j]: print('   -', t)
                for t in ty[k:l]: print('   +', t)
    print(f'{bad} functions differ')
    if not args or args[:1] == ['first']:
        for a, o, v, w, z in badlist[:20]: print(f'  data {v:x} is {w:x} at {a:x}+{o:x}, elsewhere {z:x}')
        # order of data
        its = sorted((v, w[0]) for v, w in dm.items()); last = 0; n = 0
        for v, w in its:
            if w - v != last and n < 25: print(f'  data shift: original {v:x} -> built {w:x} ({w - v:+x})'); n += 1
            last = w - v
main()
