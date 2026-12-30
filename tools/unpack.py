"""Extract the three release archives (read only) into <product>/ref/.   python3 -I tools/unpack.py"""
import subprocess, sys, zipfile
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import installz
HERE = Path(__file__).resolve().parent.parent
BASE = Path.home().joinpath('Claude/ibw/bbs/software/MAJORBBS-WORLDGROUP/2 Modules/Chat & Teleconference')
NT = {'anxhotel-nt': 'HOTEL (Annex)/HOTELeconference - ANXHOTEL 2.00 NT.zip',
      'anxglob-nt': 'HOTEL (Annex)/ANNEX Globals - ANXGLOB 1.04 NT.zip'}
DOS = 'HOTELeconference/HOTELeconference 1.09 [W2HOTEL].zip'

def nt(product):
    """{name: bytes} of the InstallShield 3 payload."""
    with zipfile.ZipFile(BASE / NT[product]) as z:
        data = z.read(next(n for n in z.namelist() if n.upper() == 'DISK1.Z'))
    return {n: installz.explode(p) for n, _, _, _, p in installz.members(data)}

def dos():
    """{name: bytes}; members named *.xx_ are compress(1) files."""
    out = {}
    with zipfile.ZipFile(BASE / DOS) as z:
        for n in z.namelist():
            b = z.read(n)
            out[n] = subprocess.run(['gzip', '-dc'], input=b, capture_output=True, check=True).stdout if b[:2] == b'\x1f\x9d' else b
    return out

if __name__ == '__main__':
    for product in sys.argv[1:] or list(NT) + ['w2hotel-dos']:
        ref = HERE / product / 'ref'; ref.mkdir(parents=True, exist_ok=True)
        for n, b in (dos() if product == 'w2hotel-dos' else nt(product)).items(): (ref / Path(n.replace('\\','/')).name).write_bytes(b)
