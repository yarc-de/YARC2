"""Symbole aus den KiCad-Standardbibliotheken laden und 'extends' aufloesen."""
import copy, os, sys
sys.path.insert(0, os.path.dirname(__file__))
from sexp import parse, find, findall, Sym
SYMDIR="/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols"
_cache={}
PRJLIB=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","kicad","lib")
def lib(name):
    if name not in _cache:
        path=os.path.join(PRJLIB,name+".kicad_sym") if name=="YARC" else os.path.join(SYMDIR,name+".kicad_sym")
        _cache[name]=parse(open(path).read())[0]
    return _cache[name]
def raw(libname,sym):
    for s in findall(lib(libname),"symbol"):
        if s[1]==sym: return s
    raise KeyError(libname+":"+sym)
def flat(libname,sym):
    """Gibt ein in sich geschlossenes Symbol zurueck (extends aufgeloest), Name ohne Lib-Prefix."""
    s=copy.deepcopy(raw(libname,sym))
    ext=find(s,"extends")
    if not ext: return s
    parent=flat(libname,ext[1])
    out=[Sym("symbol"),sym]
    childprops={(p[2] if p[1]=="private" else p[1]):p for p in findall(s,"property")}
    for e in parent[2:]:
        if isinstance(e,list) and e[0]=="property" and (e[2] if e[1]=="private" else e[1]) in childprops:
            out.append(childprops.pop(e[2] if e[1]=="private" else e[1]))
        elif isinstance(e,list) and e[0]=="symbol":
            e=copy.deepcopy(e); e[1]=e[1].replace(ext[1],sym,1); out.append(e)
        else:
            out.append(e)
    # restliche Child-Properties vor erstem Untersymbol einfuegen
    idx=next(i for i,e in enumerate(out) if isinstance(e,list) and e[0]=="symbol")
    for p in childprops.values(): out.insert(idx,p); idx+=1
    return out
def pins(symdef):
    """Liste (nummer, name, x, y, winkel, typ) aller Pins (alle Units)."""
    res=[]
    for sub in findall(symdef,"symbol"):
        unit=int(sub[1].rsplit("_",2)[1])
        for p in findall(sub,"pin"):
            at=find(p,"at"); num=find(p,"number")[1]; nm=find(p,"name")[1]
            res.append(dict(num=num,name=nm,x=float(at[1]),y=float(at[2]),a=float(at[3]) if len(at)>3 else 0.0,type=str(p[1]),unit=unit,hidden=any(e==Sym("hide") or (isinstance(e,list) and e[0]=="hide") for e in p)))
    return res
if __name__=="__main__":
    for spec in sys.argv[1:]:
        l,s=spec.split(":")
        d=flat(l,s)
        print("==",spec)
        for p in pins(d): print("  %-4s %-14s %-14s (%7.2f,%7.2f) a=%3d u%d%s"%(p["num"],p["name"],p["type"],p["x"],p["y"],p["a"],p["unit"]," HID" if p["hidden"] else ""))
