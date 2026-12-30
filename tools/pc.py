"""Compact pseudo-C of the functions of a PE image: the instruction order is kept, temporaries are folded.

    pc.py file.DLL                 list of functions
    pc.py file.DLL all|ADDR...     pseudo-C          (names: ../names/<dll>.txt, 'addr name' per line)"""
import re, struct, sys
from pathlib import Path
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG
from pe import PE
HERE = Path(__file__).resolve().parent.parent
FULL = {}
for f, w, h, l in (('eax','ax','ah','al'),('ebx','bx','bh','bl'),('ecx','cx','ch','cl'),('edx','dx','dh','dl')):
    for r in (f, w, h, l): FULL[r] = f
for f, w in (('esi','si'),('edi','di'),('ebp','bp'),('esp','sp')): FULL[f] = f; FULL[w] = f
TEMP = ('eax', 'ecx', 'edx')
MSGF = {'prfmsg','stgopt','numopt','ynopt','lngopt','chropt','getmsg','rawmsg','tokopt','hexopt','fsdroom','getasc','anxstgopt','prfmlt','profan'}

from genmsg import entries
def msgnames(path): return entries(path.read_bytes().decode('latin1'))

class Dec:
    def __init__(self, path):
        self.pe = PE(path); self.names = {}
        stem = Path(path).stem.lower()
        f = HERE / 'names' / (stem + '.txt')
        if f.exists():
            for l in f.read_text().splitlines():
                w = l.split()
                if len(w) >= 2 and not l.startswith('#'): self.names[int(w[0], 16)] = w[1]
        if self.pe.exp.get(0x401458) == '_HotelInitialize':      # an add-on of the hotel: the support units
            for l in (HERE / 'names/support.txt').read_text().splitlines():
                w = l.split(); self.names.setdefault((self.pe.code if w[0] == '1' else self.pe.data) + int(w[1], 16), w[2])
        self.off = {}                                         # struct member names: 'glob off name'
        g = HERE / 'names/offsets.txt'
        if g.exists():
            for l in g.read_text().splitlines():
                w = l.split(); self.off[w[0], int(w[1])] = w[2]
        m = [q for q in Path(path).parent.iterdir() if q.name.lower() == stem + '.msg']
        self.msg = msgnames(m[0]) if m else []
    def symb(self, v):
        n = self.pe.sym(v, self.names)
        if n is None: return None
        m = re.match(r'd[0-9a-f]+(".*)$', n, re.S)
        return m[1] if m and v not in self.names else n
    def imm(self, i, op):
        v = op.imm
        for r in range(i.address, i.address + i.size):
            if r in self.pe.rel and self.pe.dw(r) == v & 0xffffffff: 
                s = self.symb(v & 0xffffffff)
                if s: return s if s[0] == '"' else '&' + s if self.pe.indata(v) else s
        v = v if v < 0x80000000 else v - (1 << 32)
        if self.hide and abs(v) > 1: return 'K'
        return str(v) if abs(v) < 4096 else hex(v)

    def func(self, s, out):
        pe = self.pe; pe.functions(); self.hide = s in pe.secret(); vis = pe._vis[s]; addrs = sorted(vis); tab = getattr(pe, 'tab', {})
        if self.hide and len(vis) < 20: out.append(f'=== {s:x} (hidden)'); return     # scramble()
        lead = {s}; succ = {}
        for a in addrs:
            i = vis[a]
            if i.mnemonic.startswith('j'):
                if i.operands[0].type == X86_OP_IMM: ts = [i.operands[0].imm]
                else: t = i.operands[0].mem.disp & 0xffffffff; ts = [pe.dw(t + 4 * k) for k in range(tab.get(t, 0))]
                lead |= set(ts); lead.add(a + i.size)
                succ[a] = ts + ([a + i.size] if i.mnemonic != 'jmp' else [])
            elif i.mnemonic == 'ret': succ[a] = []; lead.add(a + i.size)
        blocks = []; cur = []
        for a in addrs:
            if a in lead and cur: blocks.append(cur); cur = []
            cur.append(a)
        blocks.append(cur)
        # liveness of the temporaries
        use, deff, sx = {}, {}, {}
        for b in blocks:
            u, d = set(), set()
            for a in b:
                i = vis[a]; r, w = i.regs_access(); r = {FULL.get(i.reg_name(x)) for x in r}; w = {FULL.get(i.reg_name(x)) for x in w}
                if i.mnemonic == 'xor' and i.op_str.split(', ')[0] == i.op_str.split(', ')[-1]: r = set()
                if i.mnemonic == 'call': w |= set(TEMP)
                if i.mnemonic == 'ret': r = {'eax'}
                if i.mnemonic == 'push' and a - s < 12: r -= {'ecx', 'eax'}
                if i.mnemonic == 'pop': r = set()
                u |= {x for x in r if x in TEMP and x not in d}; d |= {x for x in w if x in TEMP}
            use[b[0]], deff[b[0]] = u, d
            sx[b[0]] = succ.get(b[-1], [b[-1] + vis[b[-1]].size])
        live = {b[0]: set() for b in blocks}; ch = True
        while ch:
            ch = False
            for b in reversed(blocks):
                o = set().union(*(live.get(x, set()) for x in sx[b[0]])) if sx[b[0]] else set()
                n = use[b[0]] | (o - deff[b[0]])
                if n != live[b[0]]: live[b[0]] = n; ch = True
        L = lambda a: f'L{a - s:x}'
        jt = {t for a in succ for t in (succ[a][:-1] if vis[a].mnemonic != 'jmp' else succ[a]) } | {t for a in succ for t in succ[a] if vis[a].mnemonic != 'jmp' and t != a + vis[a].size}
        nm = self.symb(s) or f'f{s:x}'
        usesbp = any(vis[a].op_str == 'ebp, esp' for a in addrs[:3])
        out.append(f'=== {s:x} {nm}')
        stack = []; creg = {}; writes = {}; prol = set()
        for a in addrs:
            i = vis[a]
            if i.mnemonic == 'push' and i.operands[0].type == X86_OP_REG and i.reg_name(i.operands[0].reg) in ('ebp', 'ebx', 'esi', 'edi', 'ecx'): prol.add(a)
            elif i.op_str == 'ebp, esp' or i.op_str.startswith('esp'): pass
            else: break
        for r in ('ebx', 'esi', 'edi'):                     # only registers that are restored at the end
            if not any(vis[a].mnemonic == 'pop' and vis[a].op_str == r for a in addrs): prol -= {a for a in prol if vis[a].op_str == r}
        for a in addrs:
            i = vis[a]
            if i.mnemonic in ('pop', 'push', 'call'): continue
            for x in i.regs_access()[1]:
                f = FULL.get(i.reg_name(x))
                if f in ('ebx', 'esi', 'edi'): writes.setdefault(f, []).append(i)
        for f, l in writes.items():
            if len(l) == 1 and l[0].mnemonic == 'mov' and l[0].operands[1].type == X86_OP_IMM:
                v = l[0].operands[1].imm & 0xffffffff
                if any(r in pe.rel and pe.dw(r) == v for r in range(l[0].address, l[0].address + l[0].size)) and pe.indata(v): creg[f] = v
        for b in blocks:
            st = {}; fresh = {}; flags = None
            calls = {}
            def put(x): out.append(('      ' if not lab[0] else f'{lab[0]:<6}') + x); lab[0] = ''
            def emit(x):
                m = re.match(r'([^ ]+?)(\+\+|--| = | .= )', x); lhs = m[1] if m else None
                isret = x.startswith(('return', 'if', 'goto', 'switch'))
                for r in TEMP:
                    v = st.get(r)
                    if v is None or v == r or v in x or r == lhs: continue
                    if (not isret and calls.get(r) == v) or (lhs and not isret and re.search(r'(?<![\w>])' + re.escape(lhs) + r'(?!\w)', v) and v != lhs + '-1' ):
                        if not isret and (r in later or calls.get(r) == v): put(f'{r} = {v};'); st[r] = r
                put(x)
            later = set(TEMP)
            lab = [L(b[0]) + ':' if b[0] in jt else '']
            liveout = set().union(*(live.get(x, set()) for x in sx[b[0]])) if sx[b[0]] else set()
            def memx(i, op):
                m = op.mem; sz = {1: 'b', 2: 'w', 4: '', 8: 'q', 10: 't'}.get(op.size, '')
                ba = i.reg_name(m.base) if m.base else None; ix = i.reg_name(m.index) if m.index else None
                d = m.disp
                if ba == 'ebp' and not ix:
                    return (sz + ':' if sz else '') + (f'a{(d - 8) // 4 + 1}' + (f'.{d % 4}' if d % 4 else '') if d >= 8 else f'v{-d:x}')
                sy = None
                if ba in creg and not ix:
                    n = self.symb(creg[ba] + d) or f'd{creg[ba] + d:x}'
                    return (sz + ':' if sz else '') + n
                if ba in creg and ix:
                    n = self.symb(creg[ba] + d) or f'd{creg[ba] + d:x}'
                    return (sz + ':' if sz else '') + f'{n}[{reg(ix)}' + (f'*{m.scale}' if m.scale > 1 else '') + ']'
                for r in range(i.address, i.address + i.size):
                    if r in pe.rel and pe.dw(r) == d & 0xffffffff: sy = self.symb(d & 0xffffffff)
                if sy and sy.startswith('&'): sy = sy[1:]; 
                if sy and not ba and not ix:
                    if d & 0xffffffff in pe.imp: return '&' + sy
                    return (sz + ':' if sz else '') + sy
                bx = reg(ba) if ba else ''
                if bx.startswith('&') and not ix and re.fullmatch(r'&_\w+', bx) and d == 0: return (sz + ':' if sz and sz != '' else '') + bx[2:]
                key = re.sub(r'^_', '', bx)
                nk = 'usrptr' if bx.startswith('usroff(') else 'usaptr' if bx.startswith('uacoff(') else None
                if nk and not ix and (nk, d) in self.off: return (sz + ':' if sz else '') + f'{bx}->{self.off[nk, d]}'
                if not ix and (key, d) in self.off: return (sz + ':' if sz else '') + f'{key}->{self.off[key, d]}'
                ixx = ''
                if ix: ixx = f'[{reg(ix)}' + (f'*{m.scale}' if m.scale > 1 else '') + ']'
                ds = (sy if sy else (f'+{d:x}' if d > 0 else f'-{-d:x}' if d < 0 else ''))
                if sy: return (sz + ':' if sz else '') + sy + (f'({bx})' if ba else '') + ixx
                return (sz + ':' if sz else '') + f'{par(bx)}{ixx}' + ('->' + (ds.lstrip('+') or '0') if not ix else f'.{ds or 0}')
            def par(x): return x if re.fullmatch(r"[\w&.:>\-\[\]']+", x) else f'({x})'
            def reg(r):
                f = FULL[r]
                if f in creg and r == f and f not in st:
                    n = self.symb(creg[f]) or f'd{creg[f]:x}'
                    return n if n[0] == '"' else '&' + n
                if f in st:
                    fresh[f] = False; v = st[f]
                    if calls.get(f) == v: del calls[f]
                    return v if r == f or r in ('al','ax','cl','cx','dl','dx') else f'{r}({v})'
                return r
            def val(i, op):
                if op.type == X86_OP_IMM: return self.imm(i, op)
                if op.type == X86_OP_REG: return reg(i.reg_name(op.reg))
                return memx(i, op)
            def setr(r, v, part=False):
                f = FULL[r]
                if f in TEMP: st[f] = v; fresh[f] = True
                elif f in creg: pass
                else: 
                    emit(f'{r} = {v};')
            def flushmem():                                  # a store or a call: nothing needed, order shown by position
                pass
            BIN = {'add':'+','sub':'-','and':'&','or':'|','xor':'^','imul':'*','shl':'<<','sar':'>>','shr':'>>>'}
            for idx, a in enumerate(b):
                i = vis[a]; m = i.mnemonic; o = i.operands
                later = set(); seen = set()
                for c in b[idx + 1:]:
                    j = vis[c]; r, w = j.regs_access(); r = {FULL.get(j.reg_name(x)) for x in r}; w = {FULL.get(j.reg_name(x)) for x in w}
                    if j.mnemonic == 'xor' and j.op_str.split(', ')[0] == j.op_str.split(', ')[-1]: r = set()
                    if j.mnemonic == 'call': w |= set(TEMP)
                    later |= {x for x in r if x in TEMP and x not in seen}; seen |= w
                later |= {x for x in TEMP if x not in seen and x in liveout}
                if m == 'push':
                    if a in prol: continue
                    stack.append(val(i, o[0]))
                elif m == 'pop': 
                    if stack and i.reg_name(o[0].reg) in TEMP: stack.pop()
                    continue
                elif m == 'mov' and i.op_str in ('ebp, esp', 'esp, ebp'): continue
                elif m in ('add', 'sub') and i.op_str.startswith('esp'): continue
                elif m == 'call':
                    if o[0].type == X86_OP_IMM: t = o[0].imm; f = self.symb(t) or hex(t)
                    else: f = f'(*{val(i, o[0])})'
                    std = o[0].type == X86_OP_IMM and any(self.pe.imp.get(x, ('',))[1] == f and self.pe.imp[x][0].upper().startswith(('KERNEL','USER','GDI')) for x in self.pe.imp)
                    n = 0
                    if std: n = len(stack)
                    else:
                        for c in b[idx + 1: idx + 6]:
                            j = vis[c]
                            if j.mnemonic == 'add' and j.op_str.startswith('esp'): n = j.operands[1].imm // 4; break
                            if j.mnemonic == 'pop' and j.op_str == 'ecx': n += 1; continue
                            if j.mnemonic in ('push', 'call'): break
                    args = [stack.pop() for _ in range(min(n, len(stack)))]
                    if f.lstrip('_') in MSGF and args and args[0].isdigit() and int(args[0]) < len(self.msg): args[0] = self.msg[int(args[0])]
                    e = f'{f.lstrip("_")}({",".join(args)})'
                    for r in TEMP: st.pop(r, None)
                    uses = 0; dead = False
                    for c in b[idx + 1:]:
                        j = vis[c]; r, w = j.regs_access(); r = {FULL.get(j.reg_name(x)) for x in r}; w = {FULL.get(j.reg_name(x)) for x in w}
                        if j.mnemonic == 'xor' and j.op_str == 'eax, eax': r = set()
                        if j.mnemonic == 'call': w.add('eax')
                        if 'eax' in r: uses += 1
                        if 'eax' in w: dead = True; break
                    if not dead and 'eax' in liveout and vis[b[-1]].mnemonic != 'ret': uses += 1
                    if uses == 1: st['eax'] = e; calls['eax'] = e
                    elif uses: emit(f'eax = {e};')
                    else: emit(e + ';')
                elif m in ('mov', 'movzx', 'movsx'):
                    v = val(i, o[1])
                    if m == 'movzx' and o[1].type == X86_OP_REG: v = f'u{o[1].size * 8}({v})'
                    if m == 'movsx': v = f's{o[1].size * 8}({v})'
                    if m[:3] == 'mov' and o[1].type == X86_OP_MEM and (t := o[1].mem.disp & 0xffffffff) in getattr(pe, 'btab', {}):
                        v = 'case ' + reg(i.reg_name(o[1].mem.base)) + ' of ' + ' '.join(f'{k}:{x}' for k, x in enumerate(pe.b[pe.off(t):pe.off(t) + pe.btab[t]]))
                    if o[0].type == X86_OP_REG:
                        r = i.reg_name(o[0].reg)
                        setr(r, v)
                    else: emit(f'{memx(i, o[0])} = {v};')
                elif m == 'lea':
                    x = memx(i, o[1]); x = re.sub(r'^\w:', '', x)
                    mm = o[1].mem; cb = i.reg_name(mm.base) if mm.base else None
                    if cb in creg and not mm.index:
                        n = self.symb(creg[cb] + mm.disp) or f'd{creg[cb] + mm.disp:x}'
                        setr(i.reg_name(o[0].reg), n if n[0] == '"' else '&' + n); continue
                    if x.startswith('v') or x.startswith('a'): x = '&' + x
                    else:
                        x = '+'.join(z for z in ((reg(i.reg_name(mm.base)) if mm.base else ''), (reg(i.reg_name(mm.index)) + (f'*{mm.scale}' if mm.scale > 1 else '') if mm.index else ''), (self.symb(mm.disp & 0xffffffff) if self.pe.indata(mm.disp & 0xffffffff) else ('K' if self.hide and abs(mm.disp) > 31 and mm.base != 0 else str(mm.disp) if mm.disp else ''))) if z)
                        x = x.replace('+-', '-')
                    setr(i.reg_name(o[0].reg), x)
                elif m == 'xor' and o[0].type == X86_OP_REG and i.op_str.split(', ')[0] == i.op_str.split(', ')[1]:
                    setr(i.reg_name(o[0].reg), '0')
                elif m in BIN and len(o) >= 2:
                    if o[0].type == X86_OP_REG:
                        r = i.reg_name(o[0].reg)
                        if len(o) == 3: setr(r, f'{par(val(i, o[1]))}*{par(val(i, o[2]))}')
                        else:
                            y = val(i, o[1])
                            if FULL[r] in TEMP: x = f'{par(reg(r))}{BIN[m]}{par(y)}'; st[FULL[r]] = x; fresh[FULL[r]] = True
                            else: emit(f'{r} {BIN[m]}= {y};')
                            flags = ('r', r)
                    else: x = memx(i, o[0]); emit(f'{x} {BIN[m]}= {val(i, o[1])};'); flags = ('r', x)
                elif m in ('inc', 'dec', 'neg', 'not'):
                    sg = {'inc': '+1', 'dec': '-1'}.get(m)
                    if o[0].type == X86_OP_REG and FULL[i.reg_name(o[0].reg)] in TEMP:
                        r = i.reg_name(o[0].reg); st[FULL[r]] = f'{par(reg(r))}{sg}' if sg else ('-' if m == 'neg' else '~') + par(reg(r)); fresh[FULL[r]] = True; flags = ('r', r)
                    else:
                        x = val(i, o[0]) if o[0].type == X86_OP_REG else memx(i, o[0])
                        emit(f'{x}{sg[0] * 2};' if sg else f'{x} = {"-" if m == "neg" else "~"}{x};'); flags = ('r', x)
                elif m in ('cmp', 'test'):
                    x, y = val(i, o[0]), val(i, o[1]); flags = (m, x, y)
                elif m.startswith('set') and flags:
                    setr(i.reg_name(o[0].reg), f'({self.cond("j" + m[3:], flags, reg)})')
                elif m == 'cdq': st['edx'] = '(cdq)'; fresh['edx'] = False
                elif m in ('idiv', 'div'):
                    y = val(i, o[0]); x = reg('eax'); q = '/' if m == 'idiv' else '/u'
                    st['eax'] = f'{par(x)}{q}{par(y)}'; st['edx'] = f'{par(x)}{q.replace("/", "%")}{par(y)}'; fresh['eax'] = fresh['edx'] = False
                    if 'edx' in liveout: fresh['edx'] = True
                elif m == 'ret':
                    v = st.get('eax')
                    emit(f'return({v});' if v is not None else 'return;')
                elif m.startswith('j'):
                    cnd = self.cond(m, flags, reg) if m != 'jmp' else ''
                    for r in TEMP:
                        if r in st and r in liveout and st[r] != r:
                            if r not in st[r]: cnd = cnd.replace(st[r], r)
                            emit(f'{r} = {st[r]};'); 
                    if o[0].type != X86_OP_IMM:
                        t = o[0].mem.disp & 0xffffffff; emit(f'switch({reg(i.reg_name(o[0].mem.index))}) ' + ' '.join(f'{k}:{L(pe.dw(t + 4 * k))}' for k in range(tab[t])))
                    elif m == 'jmp': emit(f'goto {L(o[0].imm)};')
                    else: emit(f'if ({cnd}) goto {L(o[0].imm)};')
                else:
                    ops = ' '.join(val(i, x) for x in o); 
                    if m.startswith('rep') or m[:3] in ('sto', 'mov', 'sca', 'cmp', 'lod'):
                        emit(f'{m} edi={reg("edi")} esi={reg("esi")} ecx={reg("ecx")} eax={reg("eax")};')
                    else: emit(f'{m} {ops};')
                    if o and o[0].type == X86_OP_REG and m not in ('fld','fild','fstp','fcomp'): st.pop(FULL.get(i.reg_name(o[0].reg)), None)
            i = vis[b[-1]]
            if not i.mnemonic.startswith('j') and i.mnemonic != 'ret':
                for r in TEMP:
                    if r in st and r in liveout and st[r] != r: emit(f'{r} = {st[r]};')
            if lab[0]: emit(';')
        return out
    def cond(self, m, flags, reg):
        rel = {'je':'==','jne':'!=','jl':'<','jge':'>=','jg':'>','jle':'<=','jb':'<u','jae':'>=u','ja':'>u','jbe':'<=u','js':'<0','jns':'>=0'}.get(m, m)
        if not flags: return f'? {rel}'
        if flags[0] == 'r':
            x = reg(flags[1]) if flags[1] in FULL else flags[1]
            return f'{x} {rel} 0' if '0' not in rel else f'{x} {rel}'
        k, x, y = flags
        if k == 'test': return (x if x == y else f'{x} & {y}') + (f' {rel} 0' if '0' not in rel else ' ' + rel)
        return f'{x} {rel} {y}'

if __name__ == '__main__':
    d = Dec(sys.argv[1]); fs = d.pe.functions()
    if len(sys.argv) == 2:
        for s, e in fs: print(f'{s:x} {e - s:5} {d.names.get(s) or d.pe.exp.get(s, "")}')
    else:
        want = [s for s, _ in fs] if sys.argv[2] == 'all' else []
        if sys.argv[2] == 'app':                             # without the support units and the standard functions
            lo = min(a for a, n in d.pe.exp.items() if n == '_anxversion__me'); hi = max(a for a, n in d.pe.exp.items() if n == '_end_funcs')
            if d.pe.exp.get(0x401458) == '_HotelInitialize': lo = 0x402030
            want = [s for s, _ in fs if lo < s < hi and d.pe.exp.get(s) != '_anxversion__me' and d.pe.exp.get(s) != '_anxrequest__me']
        if not want:
            for w in sys.argv[2:]:
                if '-' in w: lo, hi = (int(x, 16) for x in w.split('-')); want += [s for s, _ in fs if lo <= s <= hi]
                else: want.append(int(w, 16))
        out = []
        for s in want: d.func(s, out)
        print('\n'.join(out))
