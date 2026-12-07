# Schriften der Box

Quellen der beiden Pixelschriften (Firmware-Konzept 5.2). Daraus erzeugt `tools/gen_fonts.py` die C-Tabellen in `components/drivers/pixel_fonts.c`.

| Datei | Schrift | Einsatz | Lizenz | Herkunft |
|---|---|---|---|---|
| `spleen-8x16.bdf` | Spleen 8×16 (2.3.0), Frederic Cambus | groß: 16 Zeichen × 4 Zeilen, Abenteuer-, Spiel- und Systemtexte | BSD-2-Clause, siehe `LICENSE.spleen` | github.com/fcambus/spleen |
| `5x8.bdf` | X11 misc-fixed 5×8 | klein: 25 Zeichen × 8 Zeilen, Service und Status | gemeinfrei („Public domain font. Share and enjoy.“) | gitlab.freedesktop.org/xorg/font/misc-misc |

Warum 5×8 und nicht 5×7: misc-fixed 5×7 hat bei Großbuchstaben keine Akzente (É wird zu E).

Der Zeichenvorrat (ASCII, Latin-1, Œ œ €) steht in `tools/gen_fonts.py`. Dieselbe Liste bekommt die App, damit der Editor Zeichen meldet, die die Box nicht darstellen kann.
