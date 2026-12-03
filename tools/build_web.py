#!/usr/bin/env python3
"""Packt die Bedienoberflaeche (web/) mit gzip und schreibt sie als C-Arrays nach
Statusdisplay/WebAssets.h. Der ESP32 liefert sie mit "Content-Encoding: gzip" aus,
der Browser entpackt sie selbst. Spart rund zwei Drittel Flash gegenueber Klartext.

Aufruf (nach jeder Aenderung in web/):
    python3 tools/build_web.py           # WebAssets.h neu schreiben
    python3 tools/build_web.py --check   # nur pruefen, ob WebAssets.h aktuell ist (CI)

Die Ausgabe haengt nur vom Inhalt ab (gzip ohne Zeitstempel), ein unveraenderter
Stand erzeugt also eine identische Datei.
"""
import gzip
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WEB = ROOT / "web"
OUT = ROOT / "Statusdisplay" / "WebAssets.h"

# Name im Code, Datei, Content-Type
ASSETS = [
    ("APP_CSS", "app.css", "text/css"),
    ("APP_JS", "app.js", "application/javascript"),
    ("INDEX_HTML", "index.html", "text/html; charset=utf-8"),
    ("SETTINGS_HTML", "settings.html", "text/html; charset=utf-8"),
    ("VALUES_HTML", "values.html", "text/html; charset=utf-8"),
]


def render() -> str:
    out = [
        "// WebAssets.h - Bedienoberflaeche, gzip-gepackt.",
        "// AUTOMATISCH ERZEUGT von tools/build_web.py aus web/ - nicht von Hand aendern!",
        "#pragma once",
        "#include <Arduino.h>",
        "",
        "struct WebAsset {",
        "  const uint8_t* data;   // gzip",
        "  size_t len;",
        "  const char* type;      // Content-Type",
        "};",
        "",
    ]
    total_raw = total_gz = 0
    for name, fn, ctype in ASSETS:
        raw = (WEB / fn).read_bytes()
        gz = gzip.compress(raw, compresslevel=9, mtime=0)
        total_raw += len(raw)
        total_gz += len(gz)
        out.append(f"// {fn}: {len(raw)} Byte -> {len(gz)} Byte gzip")
        out.append(f"static const uint8_t {name}_GZ[] PROGMEM = {{")
        for i in range(0, len(gz), 24):
            out.append("  " + ",".join(f"0x{b:02x}" for b in gz[i:i + 24]) + ",")
        out.append("};")
        out.append(f'static const WebAsset {name} = {{{name}_GZ, sizeof({name}_GZ), "{ctype}"}};')
        out.append("")
    out.append(f"// gesamt: {total_raw} Byte -> {total_gz} Byte")
    out.append("")
    return "\n".join(out)


def main() -> int:
    text = render()
    if "--check" in sys.argv:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
            print("WebAssets.h ist nicht aktuell: python3 tools/build_web.py ausfuehren und mit einchecken")
            return 1
        print("WebAssets.h ist aktuell")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(text.strip().splitlines()[-1].replace("// ", ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
