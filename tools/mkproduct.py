"""Write the private header of each module that has a product of its own (LIC*.H): the number and code of the
product and the steps of scramble(), read from the original.  Prints none of them."""
import sys
from pathlib import Path
from capstone.x86 import X86_OP_IMM, X86_OP_MEM
from pe import PE
HERE = Path(__file__).resolve().parent.parent
MODULES = {'anxhotel-nt': {'anxhyaht': 'LICYAHT', 'anxhsoli': 'LICSOLI', 'anxhgraf': 'LICGRAF', 'anxhacts': 'LICACTS', 'anxhotel': 'LICHOTEL'},
           'anxglob-nt': {'anxteleg': 'LICTELEG', 'anxunote': 'LICUNOTE', 'anxglob': 'LICGLOB'}}
made = 0
for folder, name, head in [(f, n, h) for f, d in MODULES.items() for n, h in d.items()]:
    ref = next(q for q in (HERE / folder / 'ref').iterdir() if q.name.lower() == name + '.dll')
    p = PE(ref); p.functions(); i = p.b.find(b'[[[DLLVERSION'); pid = p.data + i + 24 - p.sec['DATA'][2]
    s = next(s for s in sorted(p.secret()) if len(p._vis[s]) < 20); step, plus, mix, minus = 1, 0, None, None
    for i in p._vis[s].values():
        o = i.operands
        if i.mnemonic == 'lea' and o[1].mem.index: step = (1 + o[1].mem.scale) * (1 if step > 0 else -1)
        elif i.mnemonic == 'neg': step = -step
        elif len(o) > 1 and o[-1].type == X86_OP_IMM:
            v = o[-1].imm - (1 << 32 if o[-1].imm >> 31 else 0)
            if i.mnemonic == 'xor': mix = v
            elif i.mnemonic == 'mov' and v == 5 or i.mnemonic == 'imul': step = v
            elif i.mnemonic in ('add', 'mov'): plus = v
            elif i.mnemonic == 'sub': minus = v
            elif i.mnemonic == 'shl': step <<= v
    par = lambda v: f'({v}L)' if v < 0 else f'{v}L'
    rows = [('ACTPRODID', f'{p.dw(pid)}L', 'number of this product'), ('ACTPRODUCT', f'"{p.cstr(pid + 4)}"', 'and its code'),
            ('ACTSTEP', par(step), 'the numbers in scramble()'), ('ACTPLUS', par(plus), '')]
    if minus is not None: rows.append(('ACTMINUS', par(minus), ''))
    if mix is not None: rows.append(('ACTMIX', par(mix), ''))
    bar = ' ' + '*' * 75; line = lambda t: ' *   ' + t.ljust(70) + '*\n'
    out = '/' + bar[1:] + '\n' + line('') + line(head + '.H') + line('') + line(f'Constants of the activation of {name.upper()}.  Do not publish or') + line('commit this file.') + line('') + bar + '/\n\n'
    for n, v, c in rows: out += f'#define {n:<11}{v}'.ljust(35) + (f'/* {c}'.ljust(41) + '*/' if c else '') + '\n'
    (HERE / folder / 'src' / (head + '.H')).write_text(out); made += 1
print(made, 'headers written')
