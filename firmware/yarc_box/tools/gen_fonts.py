#!/usr/bin/env python3
# ─────────────────────────────────────────────────────────────────────────────
# @file    gen_fonts.py
# @brief   Erzeugt aus den BDF-Schriften in fonts/ die C-Tabellen der Box
#          (components/drivers/pixel_fonts.c).
# @layer   Werkzeug (läuft auf dem Mac, nicht auf der Box)
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
#
# Aufruf (aus firmware/yarc_box):   python3 tools/gen_fonts.py
#
# Format je Schrift: sortierte Liste der Codepoints und je Glyphe `height`
# Bytes, eine Zeile je Byte, Bit 7 = linkes Pixel. Glyphen werden in eine
# Zelle der Größe width × height gesetzt (Grundlinie aus FONT_ASCENT).
# ─────────────────────────────────────────────────────────────────────────────
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "components" / "drivers" / "pixel_fonts.c"

# Zeichenvorrat der Box: ASCII, Latin-1 (enthält alle Zeichen für DE/FR/IT/ES
# außer Œ œ), dazu Œ œ €. Muss zu boxCharset in der App passen.
CHARSET = (
    list(range(0x20, 0x7F))
    + list(range(0xA0, 0x100))
    + [0x0152, 0x0153, 0x20AC]
)

# (Bezeichner, Quelle, Zellbreite, Zellhöhe, Beschreibung)
FONTS = [
    ("font_large", "spleen-8x16.bdf", 8, 16, "Spleen 8×16, Copyright (c) 2018-2026 Frederic Cambus, BSD-2-Clause (Text: fonts/LICENSE.spleen)"),
    ("font_small", "5x8.bdf", 5, 8, "X11 misc-fixed 5×8, gemeinfrei"),
]


def load_bdf(path):
    """Liest eine BDF-Datei: {codepoint: [(x, y), …]} in Zellkoordinaten."""
    text = path.read_text(encoding="latin-1")
    ascent = int(re.search(r"^FONT_ASCENT (\d+)", text, re.M).group(1))
    glyphs = {}
    pattern = r"ENCODING (\d+).*?BBX (-?\d+) (-?\d+) (-?\d+) (-?\d+)\nBITMAP\n(.*?)ENDCHAR"
    for m in re.finditer(pattern, text, re.S):
        cp, w, h, xo, yo = map(int, m.groups()[:5])
        rows = [int(r, 16) for r in m.group(6).split()]
        bits = (w + 7) // 8 * 8  # BDF-Zeilen sind auf ganze Bytes aufgefüllt
        glyphs[cp] = [
            (x + xo, ascent - (yo + h) + r)
            for r, v in enumerate(rows)
            for x in range(w)
            if v >> (bits - 1 - x) & 1
        ]
    return glyphs


def encode(pixels, width, height):
    """Glyphe als `height` Bytes, Bit 7 = linkes Pixel."""
    rows = [0] * height
    for x, y in pixels:
        if not (0 <= x < width and 0 <= y < height):
            raise ValueError(f"Pixel ({x},{y}) außerhalb der Zelle {width}×{height}")
        rows[y] |= 0x80 >> x
    return rows


def main():
    out = [
        "/**",
        " * @file    pixel_fonts.c",
        " * @brief   Pixelschriften der Box. ERZEUGT von tools/gen_fonts.py – nicht von Hand ändern.",
        " * @layer   drivers (C, Daten)",
        " * @license Code PolyForm-Noncommercial-1.0.0, © 2026 yarc.de. Glyphen: siehe Kommentar je Schrift.",
        " */",
        '#include "pixel_font.h"',
        "",
    ]
    for name, src, width, height, desc in FONTS:
        glyphs = load_bdf(ROOT / "fonts" / src)
        missing = [cp for cp in CHARSET if cp not in glyphs]
        if missing:
            sys.exit(f"{src}: fehlende Zeichen {''.join(map(chr, missing))}")
        out.append(f"/* {desc} */")
        out.append(f"static const uint16_t {name}_cp[{len(CHARSET)}] = {{")
        for i in range(0, len(CHARSET), 12):
            out.append("    " + ", ".join(f"0x{cp:04X}" for cp in CHARSET[i:i + 12]) + ",")
        out.append("};")
        out.append(f"static const uint8_t {name}_bm[{len(CHARSET)}][{height}] = {{")
        for cp in CHARSET:
            rows = encode(glyphs[cp], width, height)
            label = chr(cp) if cp > 0x20 and cp not in (0x5C, 0x2A) else f"U+{cp:04X}"
            out.append("    {" + ", ".join(f"0x{r:02X}" for r in rows) + f"}}, /* {label} */")
        out.append("};")
        out.append(f"const pixel_font_t {name} = {{")
        out.append(f"    .width = {width}, .height = {height}, .count = {len(CHARSET)},")
        out.append(f"    .codepoints = {name}_cp, .bitmaps = &{name}_bm[0][0],")
        out.append("};")
        out.append("")
    OUT.write_text("\n".join(out), encoding="utf-8")
    print(f"{OUT.relative_to(ROOT)}: {len(FONTS)} Schriften, je {len(CHARSET)} Zeichen")


if __name__ == "__main__":
    main()
