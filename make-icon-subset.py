#!/usr/bin/env python3
"""Regenerate MaterialSymbolsRounded-subset.ttf from MSYM_MAP in main.cpp.

CatPP draws every chrome icon as a glyph of the Material Symbols Rounded
variable font. A full font is ~15 MB, so the exe only embeds the handful of
codepoints the app actually uses; the full .ttf next to the exe is preferred at
runtime when it is there.

Run this whenever MSYM_MAP gains (or loses) an entry, then rebuild the resource
so RCDATA 104 picks up the new subset:

    python make-icon-subset.py
    build.bat res
    build.bat

Requires fontTools:  pip install fonttools
"""

import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
MAIN = ROOT / "main.cpp"
FULL = ROOT / "MaterialSymbolsRounded.ttf"
OUT = ROOT / "MaterialSymbolsRounded-subset.ttf"

# Glyphs drawn by codepoint instead of through MSYM_MAP would go here, so they
# survive subsetting even though they are not listed in the table.
EXTRA_CODEPOINTS = [
    # nothing extra today - kept as a hook for dynamically looked-up glyphs
]


def msym_codepoints():
    """Every 0xXXXX value in the MSYM_MAP table of main.cpp, in source order."""
    text = MAIN.read_text(encoding="utf-8", errors="replace")
    start = text.find("MSYM_MAP[]")
    if start < 0:
        sys.exit("MSYM_MAP table not found in main.cpp")
    end = text.find("};", start)
    if end < 0:
        sys.exit("MSYM_MAP table is not terminated")
    table = text[start:end]
    cps = []
    for m in re.finditer(r"\{\s*L\"[^\"]*\"\s*,\s*0x([0-9A-Fa-f]{4,6})\s*\}", table):
        cp = int(m.group(1), 16)
        if cp not in cps:
            cps.append(cp)
    if not cps:
        sys.exit("no codepoints parsed out of MSYM_MAP")
    return cps + [c for c in EXTRA_CODEPOINTS if c not in cps]


def main():
    if not FULL.exists():
        sys.exit(f"missing full font: {FULL.name}")
    try:
        import fontTools  # noqa: F401
    except ImportError:
        sys.exit("fontTools is required: pip install fonttools")

    cps = msym_codepoints()
    unicodes = ",".join(f"U+{cp:04X}" for cp in cps)
    print(f"{len(cps)} codepoints: {unicodes}")
    cmd = [
        sys.executable, "-m", "fontTools.subset", str(FULL),
        f"--unicodes={unicodes}",
        f"--output-file={OUT}",
    ]
    subprocess.run(cmd, check=True)
    print(f"wrote {OUT.name} ({OUT.stat().st_size / 1024:.0f} KB)")
    print("now run:  build.bat res   then   build.bat")


if __name__ == "__main__":
    main()
