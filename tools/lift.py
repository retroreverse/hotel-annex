"""Working aid: shows the code of a 16-bit function as rough statements.  lift.py DLL SEG START END [DATASEG]"""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from nedis import listing
from ne import NE
path, seg, start, end = sys.argv[1], int(sys.argv[2]), int(sys.argv[3], 16), int(sys.argv[4], 16)
rows = listing(path, seg, start, end)
n = NE(path); ds = None
for a, l, t, note in rows:
    m = re.match(r'seg S(\d+)$', note)
    if m and ds is None: ds = int(m[1])
if len(sys.argv) > 5: ds = int(sys.argv[5])
data = n.segs[ds - 1]['data'] if ds else b''
names = {o: s for s, o in n.names}; entry = {v: names.get(k, '') for k, v in n.entries.items()}
REG = 'ax bx cx dx si di es al ah bl bh cl ch dl dh ds'.split()
LOW = {'al': 'ax', 'ah': 'ax', 'bl': 'bx', 'bh': 'bx', 'cl': 'cx', 'ch': 'cx', 'dl': 'dx', 'dh': 'dx'}
JCC = {'je': '==', 'jne': '!=', 'jl': '<', 'jge': '>=', 'jg': '>', 'jle': '<=', 'jb': '<u', 'jae': '>=u', 'ja': '>u', 'jbe': '<=u', 'js': '<0', 'jns': '>=0'}
def num(s):
    if re.fullmatch(r'-?0x[0-9a-f]+', s):
        v = int(s, 16); v = v - 65536 if v >= 0xff00 else v
        return str(v)
    return s
def target(t): return int(re.findall(r'0x([0-9a-f]+)', t)[-1], 16)
labels = set(); tables = {}
idx = {r[0]: i for i, r in enumerate(rows)}
for a, l, t, note in rows:
    if re.match(r'(j\w+|loop) 0x[0-9a-f]+$', t): labels.add(target(t))
    if t.startswith('dw '): labels.add(target(t))
def split(t):
    op, _, r = t.partition(' '); return op, [x.strip() for x in r.split(',')] if r else []
def usedef(t):
    op, ar = split(t); use, de = set(), set()
    regs = lambda s: {LOW.get(r, r) for r in re.findall(r'\b(ax|bx|cx|dx|si|di|al|ah|bl|cl|dl|dh)\b', s)}
    if op in ('mov', 'lea', 'les', 'lds'):
        use |= regs(ar[1])
        if '[' in ar[0] or ':' in ar[0]: use |= regs(ar[0])
        else: de |= regs(ar[0])
        if op == 'les' : pass
    elif op == 'pop': de |= regs(ar[0])
    elif op == 'xor' and ar[0] == ar[1]: de |= regs(ar[0])
    elif op == 'imul' and len(ar) == 3: use |= regs(ar[1]); de |= regs(ar[0])
    elif op == 'cwd': use.add('ax'); de.add('dx')
    elif op == 'call': de |= {'ax', 'dx', 'bx'}
    else: use |= regs(' '.join(ar))
    if op in ('idiv', 'div', 'mul', 'imul') and len(ar) == 1: use.add('ax')
    if op == 'retf': use.add('ax')
    return use, de
# liveness of ax, bx, dx
succ = {}
for i, (a, l, t, note) in enumerate(rows):
    op, ar = split(t); s = []
    if op == 'jmp':
        if re.fullmatch(r'0x[0-9a-f]+', ar[0]): s = [target(t)]
        else: s = sorted(x for x in labels if x > a - 0x4000)[:0]
    elif op in ('retf', 'ret', 'dw'): s = []
    else:
        s = [a + l]
        if op.startswith('j') or op == 'loop': s.append(target(t))
    succ[a] = s
live = {r[0]: set() for r in rows}; ud = {r[0]: usedef(r[2]) for r in rows}
for _ in range(6):
    for a, l, t, note in reversed(rows):
        o = set().union(*[live.get(x, set()) for x in succ[a]]) if succ[a] else set()
        live[a] = (o - ud[a][1]) | ud[a][0]
def s_at(o):
    e = data.find(b'\0', o); s = data[o:e]
    if 1 < len(s) < 300 and all(32 <= c < 127 or c in (10, 13, 27, 7) for c in s): return '"' + s.decode().encode('unicode_escape').decode() + '"'
R = {}; stack = []; flags = ('?', '0'); out = []; count = 0; pend = None
def reset():
    for r in REG: R[r] = r
reset()
def mem(s, note=''):
    m = re.match(r'(?:(BYTE|WORD|DWORD) PTR )?(?:(\w\w):)?(.*)$', s); size, sg, x = m[1], m[2], m[3]
    b = {'BYTE': '.b', 'DWORD': '.L'}.get(size, '')
    if x.startswith('['):
        inner = x[1:-1]
        m = re.match(r'bp([+-]0x[0-9a-f]+)?$', inner)
        if m:
            o = int(m[1] or '0', 16); return ('a%x' % o if o > 0 else 'v%x' % -o) + b
        m = re.match(r'(\w\w)(?:\+(\w\w))?([+-]0x[0-9a-f]+)?$', inner)
        o = int(m[3] or '0', 16); base = R[m[1]] + ('+' + R[m[2]] if m[2] else '')
        if m[1] == 'bp': return f'&v[{R[m[2]]}{o:+x}]'
        if sg in (None, 'ds'): return f'g{o & 65535:x}[{base}]' + b
        if sg == 'ss': return f'SS{o:+x}[{base}]' + b
        if re.search(r'[+*/ -]', base) and not base.startswith('('): base = '(' + base + ')'
        return f'{base}->{o & 65535:x}' + b
    if re.match(r'0x', x):
        if sg == 'ds' or sg is None: return 'g%x' % int(x, 16) + b
        if note and not note.endswith('seg') and not note.startswith('seg'): return note + b
        return f'{R[sg]}:{x}' + b
    return x
def val(s, note=''):
    if s in REG: return R[s]
    if 'PTR' in s or '[' in s or re.match(r'\w\w:', s): return mem(s, note)
    if note.startswith('seg') or note.endswith('seg'): return note
    return num(s)
def emit(s): out.append('    ' + s)
def pair(hi, lo):
    """one 32-bit value from its two words, else None"""
    m, k = re.match(r'(.*?->|v|a|g)([0-9a-f]+)$', hi), re.match(r'(.*?->|v|a|g)([0-9a-f]+)$', lo)
    if m and k and m[1] == k[1] and int(m[2], 16) - int(k[2], 16) == (-2 if m[1] == 'v' else 2): return lo + ':L'
    if hi == 'DS':
        if re.fullmatch(r'-?\d+', lo): return s_at(int(lo) & 65535) or '&g%x' % (int(lo) & 65535)
        return '&g(' + lo + ')'
    if hi == 'SS': return lo
    m = re.match(r'(r\d+)h$', hi)
    if m and lo.startswith(m[1]): return lo
    if hi == '0' and re.fullmatch(r'-?\d+', lo) : return None
    m = re.match(r'(.*):L$', lo)
    k = re.match(r'(v|g|a)([0-9a-f]+)\+(.*)$', lo)
    if k and pair(hi, k[1] + k[2]): return k[1] + k[2] + ':L+' + k[3]
    if hi.endswith('->2') and lo.endswith('->0') and hi[:-1] == lo[:-1]: return lo + ':L'
    k = re.match(r'(.*->)([0-9a-f]+)\+(.*)$', lo)
    if k and pair(hi, k[1] + k[2]): return k[1] + k[2] + ':L+' + k[3]
def args(k):
    global stack
    take, stack = (stack[-k:], stack[:-k]) if k else ([], stack)
    take = take[::-1]; res = []      # first argument first, low word first
    while take:
        if len(take) > 1:
            p = pair(take[1], take[0])
            if p: res.append(p); take = take[2:]; continue
        res.append(take.pop(0))
    return ', '.join(res)
def store(d, v):
    global pend
    m = re.match(r'\s*(.*?) = (.*)$', out[-1]) if out else None
    if m and pair(m[1], d):
        p = pair(m[2], v)
        if p or (m[2] in ('0', '-1') and v == m[2]): out[-1] = f'    {d}:L = {p or v}'; return
        if re.fullmatch(r'-?\d+', m[2]) and re.fullmatch(r'-?\d+', v): out[-1] = f'    {d}:L = {(int(m[2]) << 16) + (int(v) & 65535)}L'; return
    emit(f'{d} = {v}')
def flush(a, nxt=None):
    L = set()
    for x in (nxt or []): L |= live.get(x, set())
    for r in ('ax', 'bx', 'dx'):
        if r in L and R[r] != r: emit(f'{r} := {R[r]}')
i = 0
while i < len(rows):
    a, l, t, note = rows[i]
    op, ar = split(t)
    if (seg, a) in entry: out.append(f'##### {entry[seg, a]}')
    if a in labels:
        if i and split(rows[i - 1][2])[0] not in ('jmp', 'retf') : flush(a, [a])
        out.append('%x:' % a); reset()
    if op == 'dw':
        out.append('  dw %x' % target(t)); i += 1; continue
    if op in ('enter',) or t == 'push bp': reset(); stack = []; out.append(f'\n%04x: FUNCTION locals {ar[0] if op == "enter" else 0}' % a)
    elif a and i and split(rows[i-1][2])[0] in ('retf', 'dw') and op == 'push' : reset(); stack = []; out.append(f'\n%04x: FUNCTION' % a)
    if op == 'push':
        v = ar[0]
        if v in ('ds', 'ss', 'cs', 'es'): v = {'ds': 'DS', 'ss': 'SS', 'cs': 'CS', 'es': 'ES'}[v]
        elif v == 'bp': v = 'BP'
        else: v = val(v, note)
        stack.append(v)
    elif op == 'pop':
        if ar[0] in ('ds', 'di', 'si', 'bp') and (not stack or stack[-1] in ('DS', 'BP', 'si', 'di')): pass
        elif stack: R[ar[0]] = stack.pop()
    elif op in ('enter', 'leave', 'nop'): pass
    elif op == 'retf':
        emit(f'return {R["ax"]}' + (f' (dx={R["dx"]})' if R['dx'] != 'dx' else ''))
    elif op == 'mov':
        v = val(ar[1], note)
        if ar[0] in REG:
            r = ar[0]
            if r in ('cx', 'si', 'di') and v != r: emit(f'{r} = {v}'); R[r] = r
            elif r == 'ds': pass
            elif r in ('ah', 'bh', 'dh') and v == '0': R[LOW[r]] = R[LOW[r]] + ''
            elif r in LOW: R[r] = v; R[LOW[r]] = v
            elif ar[1] in ('al',) : R[r] = R['al']
            else:
                R[r] = v
                if r == 'ax': R['al'] = 'lo(' + v + ')' if not v.endswith('.b') else v
                if r == 'dx': R['dl'] = 'lo(' + v + ')'
        else:
            if ar[1] in ('ds', 'ss'): v = ar[1].upper()
            store(val(ar[0], note), v)
    elif op == 'lea':
        x = mem(ar[1]); R[ar[0]] = '&' + x
    elif op in ('les', 'lds'):
        x = mem(ar[1], note); R['es'] = 'es'; x = x[:-2] if x.endswith('.L') else x
        if ar[0] in ('si', 'di'): R[ar[0]] = '*' + x
        else: R[ar[0]] = '*' + x
    elif op in ('add', 'sub', 'and', 'or', 'xor', 'shl', 'shr', 'sar', 'adc', 'sbb', 'imul') and len(ar) >= 2:
        if ar[0] == 'sp':
            k = int(ar[1], 16) // 2
        elif op == 'xor' and ar[0] == ar[1]:
            R[ar[0]] = '0'
            if ar[0] in ('cx', 'si', 'di'): emit(f'{ar[0]} = 0'); R[ar[0]] = ar[0]
            if ar[0] == 'ax': R['al'] = '0'
        elif op == 'or' and ar[0] == ar[1]: flags = (R[ar[0]], '0')
        else:
            sy = {'add': '+', 'sub': '-', 'and': '&', 'or': '|', 'xor': '^', 'shl': '<<', 'shr': '>>u', 'sar': '>>', 'adc': '+c', 'sbb': '-c', 'imul': '*'}[op]
            if len(ar) == 3: x, y = val(ar[1], note), val(ar[2], note)
            else: x, y = val(ar[0], note), val(ar[1], note)
            pr = lambda z: '(' + z + ')' if re.search(r'[-+|&<>^]', re.sub(r'->', '', z)[1:]) and op not in ('add',) else z
            if ar[0] in REG:
                if op == 'or' and 1: v = f'{pr(x)}|{pr(y)}'
                else: v = f'{pr(x)}{sy}{pr(y)}'
                if x == y and op == 'add': v = pr(x) + '*2'
                R[ar[0]] = v; flags = (v, '0')
                if ar[0] in ('cx', 'si', 'di'): emit(f'{ar[0]} = {v}'); R[ar[0]] = ar[0]; flags = (ar[0], '0')
                if ar[0] == 'ax': R['al'] = 'lo(' + v + ')'
            else: emit(f'{x} {sy}= {y}'); flags = (x, '0')
    elif op in ('inc', 'dec'):
        x = val(ar[0], note); c = '+' if op == 'inc' else '-'
        if ar[0] in ('cx', 'si', 'di'): emit(ar[0] + c * 2)
        elif ar[0] in REG: R[ar[0]] = x + c + '1'
        else: emit(x + c * 2)
        flags = (x, '0')
    elif op in ('neg', 'not'):
        x = val(ar[0], note)
        if ar[0] in REG: R[ar[0]] = ('-' if op == 'neg' else '~') + '(' + x + ')'
        else: emit(f'{x} = {op} {x}')
        flags = (x, '0')
    elif op == 'cwd': R['dx'] = 'sx'
    elif op == 'cbw': R['ax'] = '(int)' + R['al']
    elif op in ('idiv', 'div'):
        x, y = R['ax'], val(ar[0], note); u = 'u' if op == 'div' else ''
        R['ax'], R['dx'] = f'({x})/{u}{y}', f'({x})%{u}{y}'; R['al'] = R['ax']
    elif op in ('mul', 'imul'): R['ax'] = f'({R["ax"]})*{val(ar[0], note)}'
    elif op == 'cmp': flags = (val(ar[0], note), val(ar[1], note))
    elif op == 'test': flags = (val(ar[0], note) + '&' + val(ar[1], note), '0')
    elif op == 'call':
        near = re.match(r'0x[0-9a-f]+$', ar[0]) and note == ''
        f = ('f%04x' % int(ar[0], 16)) if near else note if ar[0].startswith('0x0:') else '(*' + mem(ar[0], note).replace('.L', '') + ')'
        if near and (seg, int(ar[0], 16)) in entry: f = entry[seg, int(ar[0], 16)]
        if near and stack and stack[-1] == 'CS': stack.pop()
        k = 0
        if i + 1 < len(rows):
            nx = rows[i + 1][2]
            if nx == 'pop cx': k = 1; i += 1
            else:
                m = re.match(r'add sp,0x([0-9a-f]+)$', nx)
                if m: k = int(m[1], 16) // 2; i += 1
        if re.match(r'(F_|N_|H_)', f):
            count += 1
            if 'FTOL' in f or f.startswith('F_LXMUL') or 'LSH' in f or 'RSH' in f: emit(f'r{count} = {f}({R["dx"]}:{R["ax"]}, {R["cx"]} {R["bx"]})')
            else:
                k = 4 if 'DIV' in f or 'MOD' in f else len(stack) - 3 if 0 else 4
                emit(f'r{count} = {f}({args(4)})')
        elif f.startswith('DOSCALLS'):
            emit(f'r{count + 1} = {f}(' + ','.join(stack[4:]) + ')'); stack = stack[:4]; count += 1
        else:
            count += 1; g = args(k)
            emit(f'r{count} = {f}({g})')
        R['ax'] = f'r{count}'; R['al'] = f'r{count}'; R['dx'] = f'r{count}h'; R['bx'] = 'bx'; R['es'] = 'es'
    elif op == 'jmp':
        if re.fullmatch(r'0x[0-9a-f]+', ar[0]): flush(a, [target(t)]); emit('goto %x' % target(t))
        else: emit('SWITCH ' + mem(ar[0]) + ' bx=' + R['bx'])
        reset()
    elif op in JCC:
        flush(a, succ[a])
        c = JCC[op]
        emit(f'if ({flags[0]} {c} {flags[1]}) goto ' + '%x' % target(t))
    elif op == 'loop': emit('loop %x' % target(t))
    else: emit('?? ' + t + ' ' + note)
    i += 1
txt = '\n'.join(out)
# tidy: drop the save area
txt = re.sub(r'\n    (r\d+) = (.*)\n    (if \(|return |\S+ = )\1(?!\d|h)(?=[ ).\n])', lambda m: f'\n    {m[3]}{m[2]}', txt)
for _ in range(6): txt = re.sub(r'\(\*((?:\w+|\w+\[\w+\])(?:->[0-9a-f]+)*)\)->', r'\1->', txt)
txt = re.sub(r'\n    ax := (r\d+|_\w+:?L?|seg S\d+)(?=\n)', '', txt); txt = re.sub(r'\n    ax := (.*)(?=\n    if \(\1 )', '', txt)
txt = re.sub(r'\n    if \((.*)\) goto (\w+)\n    goto (\w+)\n\2:', r'\n    unless (\1) goto \3\n\2:', txt)
txt = txt.replace('_USRPTR->8', 'SUBSTT').replace('_USRNUM', 'USRNUM')
print(re.sub(r'\n    ', '\n ', txt))
