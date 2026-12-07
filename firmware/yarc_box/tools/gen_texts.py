#!/usr/bin/env python3
# ─────────────────────────────────────────────────────────────────────────────
# @file    gen_texts.py
# @brief   Erzeugt aus texts/box_texts.tsv die Texttabelle der Firmware
#          (main/core/box_texts.hpp) und optional die der App (box_texts.dart).
# @layer   Werkzeug (läuft auf dem Mac, nicht auf der Box)
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
#
# Aufruf (aus firmware/yarc_box):
#   python3 tools/gen_texts.py
#   python3 tools/gen_texts.py --dart ../../../App/app/lib/core/box_texts.dart
#
# Prüft: höchstens 16 Zeichen je Text mit eingesetzten Werten, gleiche Platzhalter,
# alle Zeichen im Zeichenvorrat der Box (tools/gen_fonts.py, CHARSET).
# ─────────────────────────────────────────────────────────────────────────────
import argparse
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from gen_fonts import CHARSET  # noqa: E402  gleicher Zeichenvorrat wie die Schriften

ROOT = pathlib.Path(__file__).resolve().parent.parent
TSV = ROOT / "texts" / "box_texts.tsv"
HPP = ROOT / "main" / "core" / "box_texts.hpp"
LANGS = ["de", "en", "fr", "it", "es"]
MAX_CHARS = 16  # eine Zeile der großen Schrift (8×16 auf 128 px)

# Größte Breite der eingesetzten Werte je Schlüssel, Standard 2 (Wegpunkt 10/10).
# Entfernungen: „12,4 km“, „3,150 ft“ (DistanceFormat, App distance.dart). Ohne „ca.“
# höchstens 4 Ziffern mit Tausendertrenner (Fuß unter 0,6 mi), mit „ca.“ bis 999 km.
# Uhrzeiten (from, until, oclock) fehlen bewusst: „24.12. 14:00“ passt nie in
# eine Zeile mit Text, diese Zeilen bricht die Anzeige um (Schritt 4).
VALUE_WIDTH = {"dist": 8, "distApprox": 7}


def read_table():
    rows = []
    errors = []
    lines = [l for l in TSV.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")]
    header = lines[0].split("\t")
    if header != ["key", "kind"] + LANGS:
        sys.exit(f"Kopfzeile falsch: {header}")
    charset = set(CHARSET)
    for n, line in enumerate(lines[1:], start=2):
        cols = line.split("\t")
        if len(cols) != len(header):
            errors.append(f"Zeile {n}: {len(cols)} statt {len(header)} Spalten")
            continue
        key, kind, *texts = cols
        if kind not in ("game", "system"):
            errors.append(f"{key}: Art '{kind}' unbekannt")
        holders = sorted(re.findall(r"\{\d\}", texts[0]))
        for lang, t in zip(LANGS, texts):
            # Platzhalter mit der größten erwarteten Wertbreite einsetzen.
            shown = re.sub(r"\{\d\}", "9" * VALUE_WIDTH.get(key, 2), t)
            if len(shown) > MAX_CHARS:
                errors.append(f"{key}/{lang}: {len(shown)} Zeichen > {MAX_CHARS}: '{t}'")
            if sorted(re.findall(r"\{\d\}", t)) != holders:
                errors.append(f"{key}/{lang}: Platzhalter weichen von de ab: '{t}'")
            bad = [c for c in t if ord(c) not in charset]
            if bad:
                errors.append(f"{key}/{lang}: Zeichen nicht im Zeichenvorrat: {''.join(bad)}")
        rows.append((key, kind, texts))
    if errors:
        sys.exit("box_texts.tsv:\n  " + "\n  ".join(errors))
    return rows


def c_string(s):
    """UTF-8-String als C-Literal (Nicht-ASCII als \\x-Folgen, damit die Datei ASCII bleibt)."""
    out = ""
    for b in s.encode("utf-8"):
        if b < 0x80 and chr(b) not in '"\\':
            out += chr(b)
        else:
            out += f'\\x{b:02X}""'  # "" trennt die Hex-Folge vom nächsten Zeichen
    return f'"{out}"'


def write_hpp(rows):
    out = [
        "/**",
        " * @file    box_texts.hpp",
        " * @brief   Display-Texte der Box in 5 Sprachen. ERZEUGT von tools/gen_texts.py",
        " *          aus texts/box_texts.tsv – nicht von Hand ändern.",
        " * @layer   core (ohne ESP-IDF)",
        " * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de",
        " */",
        "#pragma once",
        "#include <cstdint>",
        "",
        '#include "lang.hpp"',
        "",
        "namespace yarc {",
        "",
        "/** Schlüssel der Texte. Kommentar = deutscher Text. */",
        "enum class TextId : uint8_t {",
    ]
    for key, kind, texts in rows:
        name = key[0].upper() + key[1:]
        out.append(f"    {name}, ///< {kind}: {texts[0]}")
    out += [
        "    Count",
        "};",
        "",
        "/** Texte als UTF-8, Index [TextId][Lang] (Reihenfolge de, en, fr, it, es). */",
        f"inline constexpr const char *kBoxTexts[{len(rows)}][{len(LANGS)}] = {{",
    ]
    for key, kind, texts in rows:
        out.append("    {" + ", ".join(c_string(t) for t in texts) + f"}}, // {key}")
    out += ["};", "", "} // namespace yarc", ""]
    HPP.write_text("\n".join(out), encoding="utf-8")
    print(f"{HPP.relative_to(ROOT)}: {len(rows)} Texte")


def dart_string(s):
    """Dart-Stringliteral. Bevorzugt '…', bei Apostroph im Text "…"."""
    q = "'" if "'" not in s or '"' in s else '"'
    body = s.replace("\\", "\\\\").replace("$", "\\$").replace(q, "\\" + q)
    return q + body + q


def write_dart(rows, path):
    out = [
        "// ERZEUGT von YARC2 firmware/yarc_box/tools/gen_texts.py aus texts/box_texts.tsv.",
        "// Nicht von Hand ändern: Texte in der TSV-Datei pflegen und neu erzeugen.",
        "// Display-Texte der Box in allen Sprachen, gleiche Tabelle wie in der",
        "// Firmware: höchstens 16 Zeichen pro Zeile.",
        "// Platzhalter {0}, {1} … werden der Reihe nach ersetzt.",
        "",
        "import 'model.dart';",
        "",
        "const Map<String, Map<Lang, String>> boxTexts = {",
    ]
    for key, kind, texts in rows:
        if kind != "game":
            continue  # Systemtexte braucht nur die Firmware
        items = ", ".join(f"Lang.{l}: {dart_string(t)}" for l, t in zip(LANGS, texts))
        out.append(f"  '{key}': {{{items}}},")
    chars = "".join(chr(c) for c in CHARSET)
    out += [
        "};",
        "",
        "/// Text für die Box in der Sprache des Abenteuers (Englisch als Rückfall).",
        "String boxText(Lang lang, String key, [List<Object> args = const []]) {",
        "  final m = boxTexts[key];",
        "  var s = m?[lang] ?? m?[Lang.en] ?? key;",
        "  for (var i = 0; i < args.length; i++) {",
        "    s = s.replaceAll('{$i}', '${args[i]}');",
        "  }",
        "  return s;",
        "}",
        "",
        "/// Zeichen, die das Display der Box darstellen kann (Schriften der Firmware).",
        "/// Andere Zeichen zeigt die Box als „?“.",
        f"const String boxCharset = {dart_string(chars)};",
        "",
        "/// Name der Sprache, in ihr selbst geschrieben.",
        "const Map<Lang, String> langNames = {",
        "  Lang.de: 'Deutsch',",
        "  Lang.en: 'English',",
        "  Lang.fr: 'Français',",
        "  Lang.it: 'Italiano',",
        "  Lang.es: 'Español',",
        "};",
        "",
    ]
    path.write_text("\n".join(out), encoding="utf-8")
    print(f"{path}: {sum(1 for r in rows if r[1] == 'game')} Spieltexte")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--dart", type=pathlib.Path, help="Pfad zu box_texts.dart der App")
    args = ap.parse_args()
    rows = read_table()
    write_hpp(rows)
    if args.dart:
        write_dart(rows, args.dart)


if __name__ == "__main__":
    main()
