"""Minimaler S-Expression-Parser/-Writer fuer KiCad-Dateien."""
import re
class Sym(str):
    pass
class Raw(str):
    """String aus einer Datei, bereits KiCad-escaped - wird unveraendert geschrieben."""
    pass
_tok = re.compile(r'\s*(?:(\()|(\))|("(?:[^"\\]|\\.)*")|([^\s()"]+))')
def parse(text):
    stack=[[]]; pos=0; n=len(text)
    while pos<n:
        m=_tok.match(text,pos)
        if not m:
            if text[pos:].strip()=="" : break
            raise ValueError(text[pos:pos+50])
        pos=m.end()
        if m.group(1): stack.append([])
        elif m.group(2):
            l=stack.pop(); stack[-1].append(l)
        elif m.group(3): stack[-1].append(Raw(m.group(3)[1:-1]))
        elif m.group(4): stack[-1].append(Sym(m.group(4)))
    return stack[0]
def q(s):
    return '"'+s.replace('\\','\\\\').replace('"','\\"')+'"'
def dump(x,ind=0):
    if isinstance(x,list):
        if all(not isinstance(e,list) for e in x):
            return "\t"*ind+"("+" ".join(atom(e) for e in x)+")"
        head=[];i=0
        while i<len(x) and not isinstance(x[i],list):
            head.append(atom(x[i])); i+=1
        s="\t"*ind+"("+" ".join(head)+"\n"
        s+="\n".join(dump(e,ind+1) for e in x[i:])
        return s+"\n"+"\t"*ind+")"
    return "\t"*ind+atom(x)
def atom(e):
    if isinstance(e,Sym): return str(e)
    if isinstance(e,Raw): return '"'+str(e)+'"'
    if isinstance(e,bool): return "yes" if e else "no"
    if isinstance(e,(int,float)):
        if isinstance(e,float):
            r=round(e,4)
            return ("%.4f"%r).rstrip("0").rstrip(".") if r!=int(r) else str(int(r))
        return str(e)
    return q(e)
def find(x,key):
    for e in x:
        if isinstance(e,list) and e and e[0]==key: return e
def findall(x,key):
    return [e for e in x if isinstance(e,list) and e and e[0]==key]
