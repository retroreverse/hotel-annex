"""Exact replacements in a source: ed.py FILE <<EOF, blocks "<<<<", "====", ">>>>"."""
import sys
p = sys.argv[1]; s = open(p).read(); bad = 0
for blk in sys.stdin.read().split('<<<<\n')[1:]:
    a, b = blk.split('>>>>')[0].split('====\n')
    if s.count(a) != 1: print('found', s.count(a), 'times:', a.splitlines()[:2]); bad = 1; continue
    s = s.replace(a, b)
open(p, 'w').write(s); sys.exit(bad)
