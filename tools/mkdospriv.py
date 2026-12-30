"""Write the private header of the DOS modules that have a product of their own (LIC*.H) from the originals: the number and
code of the product, and the steps of scramble().  Prints none of the values."""
import re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE
from nedis import listing_
B = Path(__file__).resolve().parent.parent / 'w2hotel-dos'
#        module     header    code segment, data segment, start and kind of scramble()
M = {'ANXHYAHT': ('LICYAHT', 2, 7, 0, 'mul'), 'ANXHSOLI': ('LICSOLI', 2, 7, 0, 'sub'), 'ANXHGRAF': ('LICGRAF', 2, 4, 0, 'add'),
     'ANXHACTS': ('LICACTS', 2, 8, None, ''), 'ANXHOTEL': ('LICHOTEL', 4, 12, 0, 'add'), 'ANXFEDIT': ('LICFEDIT', 2, 4, None, '')}


def constants(rows, kind):
    low = high = None
    for _, _, t, _ in rows:
        m = re.match(r'(mov|add|adc) ([ad]x),0x([0-9a-f]+)$', t)
        if m:
            op, reg, v = m[1], m[2], int(m[3], 16)
            if kind == 'mul' and op == 'mov':
                if reg == 'ax': low = v
                else: high = v
            elif kind == 'sub' and op == 'mov':
                if reg == 'dx': low = v
                else: high = v
            elif kind == 'add':
                if op == 'add': low = v
                elif op == 'adc': high = v
    v = high << 16 | low; v -= (1 << 32) * (v >> 31)
    return f'({v}L)' if v < 0 else f'{v}L'


def header(name, head, number, text, kind, step):
    bar = ' ' + '*' * 75; line = lambda t: ' *   ' + t.ljust(70) + '*\n'
    out = '/' + bar[1:] + '\n' + line('') + line(head + '.H') + line('') + line(f'Constants of the activation of {name}.  Do not publish or') + line('commit this file.') + line('') + bar + '/\n\n'
    rows = [('ACTPRODID', f'{number}L', 'number of this product'), ('ACTPRODUCT', f'"{text}"', 'and its code')]
    if step: rows.append(('ACTSTEP' if kind == 'mul' else 'ACTPLUS', step, 'the number in scramble()'))
    for n, v, c in rows: out += f'#define {n:<11}{v}'.ljust(35) + f'/* {c}'.ljust(41) + '*/\n'
    return out


if __name__ == '__main__':
    for name, (head, code, data, start, kind) in M.items():
        n = NE(B / f'ref/{name}.DL_'); d = n.segs[data - 1]['data']; at = d.index(b'[[[DLLVERSION') + 22
        number = int.from_bytes(d[at:at + 4], 'little'); text = d[at + 4:d.index(b'\0', at + 4)].decode('latin1')
        step = None
        if kind:
            rows = []
            for r in listing_(B / f'ref/{name}.DL_', code, start, start + 0x40):
                if not r[3]: rows.append(r)
                if r[2] == 'retf': break
            step = constants(rows, kind)
        (B / 'src' / (head + '.H')).write_text(header(name, head, number, text, kind, step))
    print(len(M), 'headers written')
