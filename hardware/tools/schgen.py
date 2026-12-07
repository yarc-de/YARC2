"""Kleiner Generator fuer hierarchische KiCad-10-Schaltplaene.

Verbindungen werden ueber kurze Drahtstuecke mit Labels bzw. Power-Symbolen
an jedem Pin hergestellt. Nicht belegte Pins bekommen ein No-Connect-Flag.
"""
import copy, math, os, sys, uuid as _uuid
sys.path.insert(0, os.path.dirname(__file__))
from sexp import Sym, dump, find, findall
from libs import flat, pins as libpins

FPDIR = "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints"
GRID = 1.27
STUB = 2.54
POWER_NETS = {"GND": "power:GND", "+3V3": "power:+3V3", "VBUS": "power:VBUS", "+5V": "power:+5V"}
S = Sym



REV, REV_DATE = "2", "2026-12-05"  # Schriftfeld aller Blaetter

def uid():
    return str(_uuid.uuid4())


def snap(v):
    return round(round(v / GRID) * GRID, 4)


def rot(v, r):
    c, s = round(math.cos(math.radians(r))), round(math.sin(math.radians(r)))
    return (v[0] * c + v[1] * s, -v[0] * s + v[1] * c)


def vec_angle(u):
    return {(1, 0): 0, (0, -1): 90, (-1, 0): 180, (0, 1): 270}[(round(u[0]), round(u[1]))]


def check_fp(fp):
    if not fp:
        return
    lib, name = fp.split(":")
    path = os.path.join(FPDIR, lib + ".pretty", name + ".kicad_mod")
    if lib == "YARC":   # Projekt-Footprints in kicad/lib/YARC.pretty
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "kicad", "lib", "YARC.pretty", name + ".kicad_mod")
    if not os.path.exists(path):
        raise FileNotFoundError("Footprint fehlt: " + fp)


class Part:
    def __init__(self, sheet, lib_id, ref, value, x, y, r=0, nets=None, fp=None, fields=None, nc_ok=(), unit=1, in_bom=True):
        self.sheet, self.lib_id, self.ref, self.value = sheet, lib_id, ref, value
        self.x, self.y, self.r = snap(x), snap(y), r
        self.nets = nets or {}
        self.fp, self.fields, self.unit, self.in_bom = fp, fields or {}, unit, in_bom
        lib, name = lib_id.split(":")
        self.symdef = flat(lib, name)
        self.pins = libpins(self.symdef)
        check_fp(fp)
        known = {p["num"] for p in self.pins}
        for k in self.nets:
            if k not in known:
                raise KeyError(f"{ref}: Pin {k} gibt es in {lib_id} nicht ({sorted(known)})")

    def pin_geom(self, p):
        v = rot((p["x"], -p["y"]), self.r)
        pos = (snap(self.x + v[0]), snap(self.y + v[1]))
        a = math.radians(p["a"])
        b = rot((round(math.cos(a)), -round(math.sin(a))), self.r)
        out = (-b[0], -b[1])
        return pos, out


class Sheet:
    def __init__(self, name, filename, title, paper="A3"):
        self.name, self.filename, self.title, self.paper = name, filename, title, paper
        self.uuid = uid()          # uuid der Datei
        self.sheet_uuid = uid()    # uuid des Sheet-Symbols im Root
        self.parts, self.items, self.lib_ids = [], [], set()
        self.pwr_count = 0

    def add(self, *a, **k):
        p = Part(self, *a, **k)
        self.parts.append(p)
        return p

    def text(self, s, x, y, size=2.54, bold=True):
        self.items.append([S("text"), s, [S("exclude_from_sim"), S("no")], [S("at"), snap(x), snap(y), 0],
                           [S("effects"), [S("font"), [S("size"), size, size]] + ([[S("bold"), S("yes")]] if bold else []), [S("justify"), S("left"), S("bottom")]],
                           [S("uuid"), uid()]])

    def box(self, x1, y1, x2, y2, title=None):
        self.items.append([S("rectangle"), [S("start"), snap(x1), snap(y1)], [S("end"), snap(x2), snap(y2)],
                           [S("stroke"), [S("width"), 0], [S("type"), S("dash")]], [S("fill"), [S("type"), S("none")]], [S("uuid"), uid()]])
        if title:
            self.text(title, x1 + 1.27, y1 + 3.81)


def prop_copy(libprop, value, at, hide=None):
    p = copy.deepcopy(libprop)
    p[2] = value
    a = find(p, "at")
    a[1], a[2] = at[0], at[1]
    if len(a) > 3:
        a[3] = at[2] if len(at) > 2 else 0
    if hide is not None:
        p[:] = [e for e in p if not (isinstance(e, list) and e and e[0] == "hide")]
        if hide:
            p.insert(3, [S("hide"), S("yes")])
    return p


def make_prop(name, value, at, hide=True):
    p = [S("property"), name, value, [S("at"), at[0], at[1], 0],
         [S("show_name"), S("no")], [S("do_not_autoplace"), S("no")]]
    if hide:
        p.append([S("hide"), S("yes")])
    p.append([S("effects"), [S("font"), [S("size"), 1.27, 1.27]]])
    return p


class Project:
    def __init__(self, name, root_uuid, outdir):
        self.name, self.root_uuid, self.outdir = name, root_uuid, outdir
        self.sheets = []
        self.root_items = []

    def sheet(self, *a, **k):
        s = Sheet(*a, **k)
        self.sheets.append(s)
        return s

    # ---------- Netzauswertung ----------
    def net_sheets(self):
        m = {}
        for sh in self.sheets:
            for p in sh.parts:
                for n in p.nets.values():
                    m.setdefault(n, set()).add(sh.name)
        return m

    def intended_nets(self):
        nets = {}
        for sh in self.sheets:
            for p in sh.parts:
                if p.ref.startswith("#"):
                    continue
                for num, n in p.nets.items():
                    nets.setdefault(n, set()).add((p.ref, num))
        return nets

    # ---------- Ausgabe ----------
    def symbol_instance(self, sh, p):
        sd = p.symdef
        libprops = {e[1]: e for e in findall(sd, "property") if e[1] != "private"}
        out = [S("symbol"), [S("lib_id"), p.lib_id], [S("at"), p.x, p.y, p.r], [S("unit"), p.unit],
               [S("exclude_from_sim"), S("no")], [S("in_bom"), S("yes") if p.in_bom else S("no")],
               [S("on_board"), S("yes")], [S("dnp"), S("no")], [S("uuid"), uid()]]
        for name, lp in libprops.items():
            if name.startswith("ki_"):
                continue
            la = find(lp, "at")
            lx, ly = float(la[1]), float(la[2])
            v = rot((lx, -ly), p.r)
            at = (snap(p.x + v[0]), snap(p.y + v[1]), 0)
            two = len(p.pins) == 2 and all(abs(q["x"]) < 0.01 for q in p.pins)
            if two and name in ("Reference", "Value"):
                dy = -1.27 if name == "Reference" else 1.27
                if p.r in (0, 180):
                    at, jl = (snap(p.x + 3.302), snap(p.y + dy), 0), True
                else:
                    at, jl = (p.x, snap(p.y + 2 * dy - (0.635 if dy < 0 else -0.635)), 0), False
            else:
                jl = None
            if name in ("Reference", "Value"):
                pr = prop_copy(lp, p.ref if name == "Reference" else p.value, at)
                if jl is not None:
                    a = find(pr, "at")
                    if len(a) > 3: a[3] = 0
                    eff = find(pr, "effects")
                    eff[:] = [e for e in eff if not (isinstance(e, list) and e[0] == "justify")]
                    if jl: eff.append([S("justify"), S("left")])
                out.append(pr)
            elif name == "Footprint":
                out.append(prop_copy(lp, p.fp if p.fp is not None else lp[2], (p.x, p.y, 0), hide=True))
            else:
                out.append(prop_copy(lp, lp[2], (p.x, p.y, 0), hide=True))
        for k, v in p.fields.items():
            out.append(make_prop(k, v, (p.x, p.y)))
        seen = set()
        for pin in p.pins:
            if pin["num"] in seen:
                continue
            seen.add(pin["num"])
            out.append([S("pin"), pin["num"], [S("uuid"), uid()]])
        out.append([S("instances"), [S("project"), self.name,
                    [S("path"), f"/{self.root_uuid}/{sh.sheet_uuid}", [S("reference"), p.ref], [S("unit"), p.unit]]]])
        return out

    def connect(self, sh, p, net, global_nets, extra):
        pass

    def build_sheet(self, sh, global_nets):
        items = []
        extra_parts = []
        for p in list(sh.parts):
            sh.lib_ids.add(p.lib_id)
            done_pos = {}
            visible = [q for q in p.pins if not q["hidden"]]
            hidden = [q for q in p.pins if q["hidden"]]
            for pin in visible + hidden:
                pos, out = p.pin_geom(pin)
                net = p.nets.get(pin["num"])
                if pin["hidden"] and net is None:
                    continue  # gestapelte/versteckte Pins haengen am sichtbaren Pin
                if pos in done_pos:
                    if net is not None and done_pos[pos] not in (None, net):
                        raise ValueError(f"{p.ref}: gestapelter Pin {pin['num']} mit anderem Netz")
                    continue
                done_pos[pos] = net
                if net is None:
                    if pin["type"] == "no_connect" or p.ref.startswith("#"):
                        continue
                    items.append([S("no_connect"), [S("at"), pos[0], pos[1]], [S("uuid"), uid()]])
                    continue
                if p.lib_id.startswith("power:") and p.lib_id != "power:PWR_FLAG":
                    continue
                end = (snap(pos[0] + out[0] * STUB), snap(pos[1] + out[1] * STUB))
                items.append([S("wire"), [S("pts"), [S("xy"), pos[0], pos[1]], [S("xy"), end[0], end[1]]],
                              [S("stroke"), [S("width"), 0], [S("type"), S("default")]], [S("uuid"), uid()]])
                horiz_conn = abs(out[0]) > 0.5 and p.lib_id.split(":")[0] in ("Connector_Generic", "Connector")
                if net in POWER_NETS and horiz_conn:
                    ang = vec_angle(out)
                    just = [S("justify"), S("left") if ang in (0, 90) else S("right")]
                    items.append([S("global_label"), net, [S("shape"), S("passive")], [S("at"), end[0], end[1], ang],
                                  [S("fields_autoplaced"), S("yes")],
                                  [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], just], [S("uuid"), uid()],
                                  [S("property"), "Intersheetrefs", "${INTERSHEET_REFS}", [S("at"), end[0], end[1], 0],
                                   [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], just, [S("hide"), S("yes")]]]])
                elif net in POWER_NETS:
                    lib_id = POWER_NETS[net]
                    psym = flat(*lib_id.split(":"))
                    pp = libpins(psym)[0]
                    a = math.radians(pp["a"])
                    body0 = (round(math.cos(a)), -round(math.sin(a)))
                    r = next(r for r in (0, 90, 180, 270) if rot(body0, r) == (out[0], out[1]) or
                             (round(rot(body0, r)[0]), round(rot(body0, r)[1])) == (round(out[0]), round(out[1])))
                    sh.pwr_count += 1
                    ref = f"#PWR{sh.name[:2].upper()}{sh.pwr_count:03d}"
                    extra_parts.append(Part(sh, lib_id, ref, net, end[0], end[1], r=r, nets={}, in_bom=False))
                else:
                    ang = vec_angle(out)
                    just = [S("justify"), S("left") if ang in (0, 90) else S("right"), S("bottom")]
                    if net in global_nets:
                        just = [S("justify"), S("left") if ang in (0, 90) else S("right")]
                        items.append([S("global_label"), net, [S("shape"), S("bidirectional")], [S("at"), end[0], end[1], ang],
                                      [S("fields_autoplaced"), S("yes")],
                                      [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], just], [S("uuid"), uid()],
                                      [S("property"), "Intersheetrefs", "${INTERSHEET_REFS}", [S("at"), end[0], end[1], 0],
                                       [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], just, [S("hide"), S("yes")]]]])
                    else:
                        items.append([S("label"), net, [S("at"), end[0], end[1], ang],
                                      [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], just], [S("uuid"), uid()]])
        allparts = sh.parts + extra_parts
        for p in extra_parts:
            sh.lib_ids.add(p.lib_id)
        libsyms = []
        for lid in sorted(sh.lib_ids):
            sd = copy.deepcopy(flat(*lid.split(":")))
            sd[1] = lid
            libsyms.append(sd)
        doc = [S("kicad_sch"), [S("version"), 20260306], [S("generator"), "eeschema"], [S("generator_version"), "10.0"],
               [S("uuid"), sh.uuid], [S("paper"), sh.paper],
               [S("title_block"), [S("title"), sh.title], [S("date"), REV_DATE], [S("rev"), REV],
                [S("comment"), 1, "Generiert mit tools/gen_yarc.py - Aenderungen bitte im Skript"]],
               [S("lib_symbols")] + libsyms]
        doc += sh.items + items
        for p in allparts:
            doc.append(self.symbol_instance(sh, p))
        doc.append([S("embedded_fonts"), S("no")])
        return doc

    def write(self):
        gm = self.net_sheets()
        global_nets = {n for n, s in gm.items() if len(s) > 1 and n not in POWER_NETS}
        for sh in self.sheets:
            doc = self.build_sheet(sh, global_nets)
            open(os.path.join(self.outdir, sh.filename), "w").write(dump(doc) + "\n")
        # Root
        root = [S("kicad_sch"), [S("version"), 20260306], [S("generator"), "eeschema"], [S("generator_version"), "10.0"],
                [S("uuid"), self.root_uuid], [S("paper"), "A4"],
                [S("title_block"), [S("title"), "YARC 2.0 - Hauptplatine"], [S("date"), REV_DATE], [S("rev"), REV],
                 [S("comment"), 1, "Variante V2: ESP32-S3 auf der Platine, GPS extern"]],
                [S("lib_symbols")]]
        root += self.root_items
        x, y = 30.48, 40.64
        for i, sh in enumerate(self.sheets):
            w, h = 60.96, 25.4
            root.append([S("sheet"), [S("at"), x, y], [S("size"), w, h], [S("exclude_from_sim"), S("no")],
                         [S("in_bom"), S("yes")], [S("on_board"), S("yes")], [S("dnp"), S("no")],
                         [S("fields_autoplaced"), S("yes")],
                         [S("stroke"), [S("width"), 0.1524], [S("type"), S("solid")]],
                         [S("fill"), [S("color"), 0, 0, 0, 0.0]], [S("uuid"), sh.sheet_uuid],
                         [S("property"), "Sheetname", sh.name, [S("at"), x, y - 0.7116, 0],
                          [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], [S("justify"), S("left"), S("bottom")]]],
                         [S("property"), "Sheetfile", sh.filename, [S("at"), x, y + h + 0.5846, 0],
                          [S("effects"), [S("font"), [S("size"), 1.27, 1.27]], [S("justify"), S("left"), S("top")]]],
                         [S("instances"), [S("project"), self.name, [S("path"), f"/{self.root_uuid}", [S("page"), str(i + 2)]]]]])
            x += 81.28
            if x > 250:
                x, y = 30.48, y + 50.8
        root.append([S("sheet_instances"), [S("path"), "/", [S("page"), "1"]]])
        root.append([S("embedded_fonts"), S("no")])
        open(os.path.join(self.outdir, self.name + ".kicad_sch"), "w").write(dump(root) + "\n")
