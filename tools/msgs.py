"""Message numbers and names of a .MSG file.   msgs.py file.MSG"""
import sys; from pathlib import Path; from genmsg import entries
print(' '.join(f'{i}:{n}' for i, n in enumerate(entries(Path(sys.argv[1]).read_bytes().decode('latin1')))))
