"""Mnemonics of a function without its constants: ops.py DLL ADDR"""
import sys
from pe import PE
p = PE(sys.argv[1]); p.functions()
print([(i.mnemonic, '[]' if '[' in i.op_str else '') for i in p._vis[int(sys.argv[2], 16)].values()])
