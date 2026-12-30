"""Reader for the PE images: sections, imports, exports, relocations, functions; annotated listings (needs capstone).

    pe.py file.DLL                 table of functions
    pe.py file.DLL ADDR [ADDR...]  listing of the functions at these addresses
    pe.py file.DLL data            the initialised data, item by item"""
import re, struct, sys
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import X86_OP_IMM, X86_OP_MEM

CRTEND = 0x15c                        # length of the code of c0d32.obj

class PE:
    def __init__(self, path):
        self.path = Path(path); b = self.b = self.path.read_bytes()
        pe = struct.unpack_from('<I', b, 60)[0]; self.stamp = struct.unpack_from('<I', b, pe + 8)[0]
        n, opt = struct.unpack_from('<H', b, pe + 6)[0], struct.unpack_from('<H', b, pe + 20)[0]
        self.base = struct.unpack_from('<I', b, pe + 52)[0]; self.entry = self.base + struct.unpack_from('<I', b, pe + 40)[0]
        self.sec = {}
        for i in range(n):
            p = pe + 24 + opt + 40 * i; vs, rva, size, raw = struct.unpack_from('<4I', b, p + 8)
            self.sec[b[p:p + 8].rstrip(b'\0').decode()] = (self.base + rva, size, raw, vs)
        self.code = self.sec['CODE'][0]; self.codeend = self.code + self.sec['CODE'][1]
        self.data = self.sec['DATA'][0]; self.dataend = self.data + max(self.sec['DATA'][1], self.sec['DATA'][3])
        self.rel = set(); _, size, p, _ = self.sec['.reloc']; end = p + size
        while p + 8 <= end:
            page, k = struct.unpack_from('<2I', b, p)
            if k < 8: break
            self.rel |= {self.base + page + (e & 4095) for e, in struct.iter_unpack('<H', b[p + 8:p + k]) if e >> 12}; p += k
        self.imp = {}; self.dlls = []
        raw = self.off(self.base + struct.unpack_from('<I', b, pe + 24 + 104)[0])
        while True:
            look, _, _, name, thunk = struct.unpack_from('<5I', b, raw)
            if not name: break
            dll = self.cstr(self.base + name); self.dlls.append(dll); i = 0
            while v := self.dw(self.base + (look or thunk) + 4 * i):
                nm = f'{dll}#{v & 0xffff}' if v >> 31 else self.cstr(self.base + v + 2)
                self.imp[self.base + thunk + 4 * i] = (dll, nm); i += 1
            raw += 20
        ex = self.off(self.base + struct.unpack_from('<I', b, pe + 24 + 96)[0])
        self.exp = {}; self.modname = self.cstr(self.base + struct.unpack_from('<I', b, ex + 12)[0])
        ordb, nf, nn, af, an, ao = struct.unpack_from('<6I', b, ex + 16)
        self.exports = []
        for i in range(nn):
            nm = self.cstr(self.base + self.dw(self.base + an + 4 * i)); o = struct.unpack_from('<H', b, self.off(self.base + ao) + 2 * i)[0]
            va = self.base + self.dw(self.base + af + 4 * o); self.exp[va] = nm; self.exports.append((o + ordb, nm, va))
        # import thunks: jmp [iat]
        self.thunk = {}
        for r in self.rel:
            if self.code <= r < self.codeend and b[self.off(r) - 2:self.off(r)] == b'\xff\x25' and self.dw(r) in self.imp:
                self.thunk[r - 2] = self.imp[self.dw(r)][1]
        self.md = Cs(CS_ARCH_X86, CS_MODE_32); self.md.detail = True
    def off(self, va):
        for a, size, raw, _ in self.sec.values():
            if a <= va < a + size: return raw + va - a
        return None
    def dw(self, va):
        o = self.off(va); return struct.unpack_from('<I', self.b, o)[0] if o is not None else 0
    def cstr(self, va):
        o = self.off(va); return self.b[o:self.b.index(b'\0', o)].decode('latin1')
    def incode(self, a): return self.code <= a < self.codeend
    def indata(self, a): return self.data <= a < self.dataend

    def functions(self):
        """[(start, end)] by following the code; the runtime start-up and thunks are left out."""
        if hasattr(self, '_f'): return self._f
        starts = set(a for a in self.exp if self.incode(a))
        while True:
            self._walk(starts)
            tabs = {t + 4 * k for t, n in getattr(self, 'tab', {}).items() for k in range(n)}
            bad = starts & (tabs | set(getattr(self, 'btab', {})) | {self.dw(t) for t in tabs})      # the cases of a switch are no functions
            if bad: starts -= bad; self._walk(starts)
            more = {self.dw(r) for r in self.rel if r not in tabs}
            more = {v for v in more if self.incode(v) and v not in self.thunk and v not in self._vis and v not in tabs and v not in getattr(self, 'btab', {}) and min(self.exp) <= v
                    and not any(s < v < e for s, e in self._f)}
            if not more:                                     # functions that nothing refers to: gaps
                cov = sorted([(s, e) for s, e in self._f] + [(t, t + 4 * n) for t, n in getattr(self, 'tab', {}).items()] + [(t, t + n) for t, n in getattr(self, 'btab', {}).items()])
                pos = self.code + CRTEND; hi = max(self.exp[a] != '__DebuggerHookData' and a or 0 for a in self.exp)
                for s, e in cov:
                    if s >= hi: break
                    if s > pos:
                        g = self.b[self.off(pos):self.off(s)]; k = len(g) - len(g.lstrip(b'\0\x90'))
                        if k < len(g): more = {pos + k}; break
                    pos = max(pos, e)
                if not more: break
            starts |= more
        return self._f

    def _walk(self, starts):
        todo = list(starts); done = {}
        while todo:
            s = todo.pop()
            if s in done or s in self.thunk: continue
            end = s; q = [s]; vis = {}; 
            while q:
                a = q.pop()
                while a not in vis and self.incode(a):
                    i = next(self.md.disasm(self.b[self.off(a):self.off(a) + 15], a, 1), None)
                    if i is None: break
                    vis[a] = i; end = max(end, a + i.size)
                    if i.mnemonic == 'call' and i.operands[0].type == X86_OP_IMM:
                        t = i.operands[0].imm
                        if t not in self.thunk and self.incode(t): todo.append(t)
                    if i.mnemonic in ('ret', 'retf'): break
                    if i.mnemonic in ('mov', 'movzx') and i.operands[1].type == X86_OP_MEM and i.operands[1].mem.base and self.incode(i.operands[1].mem.disp & 0xffffffff):
                        n = next(vis[c].operands[1].imm for c in sorted((c for c in vis if c < a), reverse=True) if vis[c].mnemonic == 'cmp')
                        self.btab = getattr(self, 'btab', {}); self.btab[i.operands[1].mem.disp & 0xffffffff] = n + 1
                        end = max(end, (i.operands[1].mem.disp & 0xffffffff) + n + 1)
                    if i.mnemonic.startswith('j') and i.operands[0].type == X86_OP_IMM:
                        q.append(i.operands[0].imm)
                        if i.mnemonic == 'jmp': break
                    elif i.mnemonic == 'jmp':
                        m = i.operands[0].mem
                        if m.index and m.scale == 4:
                            t = m.disp & 0xffffffff; k = 0
                            while t + 4 * k in self.rel and self.incode(self.dw(t + 4 * k)) and self.dw(t + 4 * k) not in self.exp or (k == 0):
                                q.append(self.dw(t + 4 * k)); k += 1
                                if k > 600: break
                            end = max(end, t + 4 * k)
                            self.tab = getattr(self, 'tab', {}); self.tab.setdefault(t, k)
                        break
                    a += i.size
            done[s] = (end, vis)
        self._vis = {s: v for s, (e, v) in done.items()}
        self._f = sorted((s, e) for s, (e, v) in done.items())
        return self._f

    def secret(self):
        """The functions of the activation check: their constants are never shown."""
        if hasattr(self, '_secret'): return self._secret
        f = [s for s, _ in self.functions()]; out = set()
        o = self.b.find(b'%s SERIAL INVALID!'); 
        if o >= 0:
            va = next(a + o - raw for a, size, raw, _ in self.sec.values() if raw <= o < raw + size)
            show = [s for s in f if any(self.dw(r) == va for i in self._vis[s].values() for r in range(i.address, i.address + i.size) if r in self.rel)]
            if show:
                k = f.index(show[0]); out = set(f[max(0, k - 3):k])
                for s in list(out):
                    for i in self._vis[s].values():
                        if i.mnemonic == 'call' and i.operands[0].type == X86_OP_IMM and i.operands[0].imm in f: out.add(i.operands[0].imm)
        self._secret = out
        return out

    def sym(self, a, names={}):
        if a in names: return names[a]
        if a in self.imp: return '&' + self.imp[a][1]
        if a in self.thunk: return self.thunk[a]
        if a in self.exp: return self.exp[a]
        if self.incode(a): return f'f{a:x}'
        if self.indata(a):
            o = self.off(a); k = self.b.find(b'[[[DLLVERSION')
            if o is not None and k >= 0 and k + 24 <= o < k + 40: return f'd{a:x}(product)'     # never shown
            if o is not None and a not in self.rel:
                e = self.b.find(b'\0', o); s = self.b[o:e]
                if len(s) > 0 and all(32 <= c < 127 or c in (10, 13, 27, 9) for c in s) and (len(s) > 2 or self.b[o - 1] == 0):
                    return 'd%x"%s"' % (a, s.decode().replace('\n', '\\n').replace('\r', '\\r').replace('\x1b', '\\e'))
            return f'd{a:x}'
        return None

    def listing(self, s, names={}):
        self.functions(); vis = self._vis[s]; out = []
        targets = {i.operands[0].imm for i in vis.values() if i.mnemonic.startswith('j') and i.operands[0].type == X86_OP_IMM}
        for i in vis.values():
            if i.mnemonic == 'jmp' and i.operands[0].type == X86_OP_MEM:
                t = i.operands[0].mem.disp & 0xffffffff
                targets |= {self.dw(t + 4 * k) for k in range(getattr(self, 'tab', {}).get(t, 0))}
        hide = s in self.secret()
        if hide and len(vis) < 20: return [('', '(hidden)')]    # scramble()
        for a in sorted(vis):
            i = vis[a]; t = f'{i.mnemonic} {i.op_str}'.replace('dword ptr ', '').replace('byte ptr', 'b').replace('word ptr', 'w')
            if hide and i.mnemonic[0] != 'j' and not any(r in self.rel for r in range(a, a + i.size)): t = re.sub(r'(?<!- )(?<!\+ )0x[0-9a-f]{2,}|(?<=, )\d\d+', 'K', t)
            for r in range(a, a + i.size):
                if r in self.rel:
                    v = self.dw(r); nm = self.sym(v, names)
                    if nm: t = t.replace(hex(v), nm)
            if i.mnemonic == 'call' and i.operands[0].type == X86_OP_IMM: t = 'call ' + (self.sym(i.operands[0].imm, names) or '?')
            if i.mnemonic.startswith('j'):
                if i.operands[0].type == X86_OP_IMM: t = f'{i.mnemonic} L{i.operands[0].imm - s:x}'
                else:
                    tb = i.operands[0].mem.disp & 0xffffffff
                    if tb in getattr(self, 'tab', {}): t = 'switch ' + ' '.join(f'L{self.dw(tb + 4 * k) - s:x}' for k in range(self.tab[tb]))
            out.append((f'L{a - s:x}:' if a in targets else '', t))
        return out

if __name__ == '__main__':
    p = PE(sys.argv[1])
    if len(sys.argv) == 2:
        print(p.modname, 'entry', hex(p.entry), 'stamp', hex(p.stamp)); print('exports', p.exports)
        for s, e in p.functions(): print(f'{s:x} {e - s:5} {p.exp.get(s, "")}')
    else:
        for a in sys.argv[2:]:
            s = int(a, 16); print(f'== {p.sym(s)}')
            for l, t in p.listing(s): print(f'{l:6}{t}')
