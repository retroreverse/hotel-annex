"""First draft of a source for Worldgroup 2.00 DOS from one for Worldgroup NT: the names of the types.

    port.py FROM.C TO.C"""
import re, sys
T = {'UCHAR': 'unsigned char', 'CHAR': 'char', 'ULONG': 'unsigned long', 'LONG': 'long', 'USHORT': 'unsigned', 'UINT': 'unsigned',
     'SHORT': 'int', 'INT': 'int', 'VOID': 'void', 'GBOOL': 'int'}
s = open(sys.argv[1]).read()
s = re.sub(r'\b(' + '|'.join(T) + r')\b', lambda m: T[m[1]], s)
s = re.sub(r'\bHMCVFILE (?=\w)', 'FILE *', s)
s = re.sub(r'#include <windows.h>', '#include "phapi.h"', s)
B = dict(Open='opnbtv', Close='clsbtv', SetBlk='setbtv', RstBlk='rstbtv', InsertV='invbtv', UpdateV='upvbtv', Insert='insbtv', Update='updbtv',
         Delete='delbtv', CountRec='cntrbtv', Create='crtbtv')
for a, b in dict(EQ='eq', GT='gt', GE='ge', LT='lt', LE='le', LO='lo', HI='hi').items(): B['Acq' + a] = ('ac' if a == 'EQ' else 'a') + ('q' if a == 'EQ' else b) + 'btv'; B['Get' + a] = 'g' + b + 'btv'; B['Query' + a] = 'q' + b + 'btv'
for a, b in dict(NX='nx', PR='pr').items(): B['Get' + a] = 'g' + b + 'btv'; B['Query' + a] = 'q' + b + 'btv'
B.update(AcqNX='aqnbtv', AcqPR='aqpbtv')
s = re.sub(r'\bdfa(' + '|'.join(sorted(B, key=len, reverse=True)) + r')\b', lambda m: B[m[1]], s)
s = s.replace('DFAFILE ', 'BTVFILE ')
s = re.sub(r'(opnbtv\([^;]*),NULL\);', r'\1);', s)
s = re.sub(r'\busroff\((\w+)\)->', r'user[\1].', s); s = re.sub(r'\busroff\((\w+)\)', r'&user[\1]', s); s = re.sub(r'(\.|->)usrcls\b', r'\1class', s)
open(sys.argv[2], 'w').write(s)
