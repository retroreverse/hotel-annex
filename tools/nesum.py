"""Segments, names and entries of DLLs."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from ne import NE
for f in sys.argv[1:]:
    n = NE(f); ord_ = {o: s for s, o in n.names}
    print(Path(f).name, ' '.join(f'{s["n"]}{"C" if s["code"] else "D"}{s["size"]}' for s in n.segs), n.mods)
    print('  ', ' '.join(f'{ord_.get(i, "?")}@{i}={s}:{o:04x}' for i, (s, o) in sorted(n.entries.items(), key=lambda x: x[1])))
