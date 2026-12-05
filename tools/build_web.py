#!/usr/bin/env python3
"""Packt die Bedienoberflaeche (web/) mit gzip und schreibt sie als C-Arrays nach
Statusdisplay/WebAssets.h. Der ESP32 liefert sie mit "Content-Encoding: gzip" aus,
der Browser entpackt sie selbst. Spart rund zwei Drittel Flash gegenueber Klartext.

Aufruf (nach jeder Aenderung in web/):
    python3 tools/build_web.py           # WebAssets.h neu schreiben
    python3 tools/build_web.py --check   # nur pruefen, ob WebAssets.h aktuell ist (CI)

gzip ohne Zeitstempel: auf demselben Rechner ergibt ein unveraenderter Stand eine
identische Datei. Andere zlib-Versionen packen evtl. byteweise anders, deshalb
entpackt --check die Arrays aus WebAssets.h und vergleicht den Inhalt mit web/.
"""
import gzip
import hashlib
import re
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


def source(fn: str) -> bytes:
    """Datei aus web/; in den Seiten bekommen app.css/app.js eine Kennung aus ihrem Inhalt (?v=...),
    damit der Browser nach einem Update nicht 10 min lang die alte Fassung aus dem Cache nimmt."""
    raw = (WEB / fn).read_bytes()
    if fn.endswith(".html"):
        for asset in ("app.css", "app.js"):
            h = hashlib.sha1((WEB / asset).read_bytes()).hexdigest()[:8]
            raw = raw.replace(f'"/{asset}"'.encode(), f'"/{asset}?v={h}"'.encode())
    return raw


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
        raw = source(fn)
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


def check() -> list:
    """Fehlerliste: entpackt jedes Array aus WebAssets.h und vergleicht mit web/."""
    if not OUT.exists():
        return ["WebAssets.h fehlt"]
    text = OUT.read_text(encoding="utf-8")
    errs = []
    for name, fn, ctype in ASSETS:
        m = re.search(r"static const uint8_t " + name + r"_GZ\[\] PROGMEM = \{(.*?)\};", text, re.S)
        if not m:
            errs.append(f"{name} fehlt")
            continue
        data = bytes(int(h, 16) for h in re.findall(r"0x([0-9a-f]{2})", m.group(1)))
        try:
            raw = gzip.decompress(data)
        except OSError as e:
            errs.append(f"{name}: kein gueltiges gzip ({e})")
            continue
        if raw != source(fn):
            errs.append(f"{name} passt nicht zu web/{fn}")
        if f'static const WebAsset {name} = {{{name}_GZ, sizeof({name}_GZ), "{ctype}"}};' not in text:
            errs.append(f"{name}: Eintrag/Content-Type fehlt")
    return errs


def main() -> int:
    if "--check" in sys.argv:
        errs = check()
        if errs:
            print("WebAssets.h ist nicht aktuell (" + "; ".join(errs) + "): python3 tools/build_web.py ausfuehren und mit einchecken")
            return 1
        print("WebAssets.h ist aktuell")
        return 0
    text = render()
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(text.strip().splitlines()[-1].replace("// ", ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
