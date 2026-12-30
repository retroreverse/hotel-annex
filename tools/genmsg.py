"""Header with the message numbers of a .MSG file: a number is the position of the option in the file."""
import re
from pathlib import Path

def entries(text):
    out, pos = [], 0
    while (start := text.find('{', pos)) >= 0:
        end = start + 1
        while text[end] != '}': end += 2 if text[end] == '~' else 1
        name = re.search(r'(?m)^[ \t]*([A-Z][A-Z0-9_]*)[ \t]*$', text[pos:start])
        if name: out.append(name[1])
        pos = end + 1
    return [n for n in out if n != 'LANGUAGE']

def write(ref, unit, folder):
    msg = next(p for p in ref.iterdir() if p.name.upper().rstrip('_') in (unit + '.MSG', unit + '.MS'))
    rows = entries(msg.read_bytes().decode('latin1'))
    (folder / f'{unit}.H').write_text(''.join(f'#define {n:<10}{i}\n' for i, n in enumerate(rows)), newline='\r\n')
