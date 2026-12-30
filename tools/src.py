"""Text of functions of a source file.   src.py FILE FUNC..."""
import sys,re
s=open(sys.argv[1],encoding='latin1').read()
for f in sys.argv[2:]:
    a=re.search(r'^'+f+r'\(',s,re.M)
    if not a: print('??',f); continue
    a=s.rindex('\n\n',0,a.start()); b=s.index('\n}\n',a)+3; print(s[a+2:b])
