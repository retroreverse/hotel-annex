"""Time in the PE headers and __DATE__/__TIME__ strings of the modules: the entries for modules.py."""
import re, struct, sys
from pathlib import Path
MON = 'Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec'.split()
for f in sys.argv[1:]:
    b = Path(f).read_bytes(); s = struct.unpack_from('<I', b, struct.unpack_from('<I', b, 60)[0] + 8)[0]; d, t = s & 0xffff, s >> 16
    link = f'{1980 + (d >> 9)}-{d >> 5 & 15:02}-{d & 31:02} {t >> 11:02}:{t >> 5 & 63:02}:{(t & 31) * 2:02}'
    m = re.search(rb'(%s) ([ \d]\d) (\d{4})\0(\d\d:\d\d:\d\d)\0' % '|'.join(MON).encode(), b)
    print(Path(f).name, 'compiled', f'{m[3].decode()}-{MON.index(m[1].decode()) + 1:02}-{int(m[2]):02} {m[4].decode()}' if m else None, 'linked', link)
