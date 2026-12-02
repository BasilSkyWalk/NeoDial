"""Render FosiOS's own Inter sizes with the engine's font builder."""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "engine" / "tools"))

font_build = __import__("font_build")

CONFIG = ROOT / "assets" / "fonts.json"
STYLE = ROOT / ".clang-format"
SOURCE = ROOT / "src" / "fosios" / "fonts.c"
HEADER = ROOT / "src" / "fosios" / "include" / "fosios" / "fonts.h"


def fosios_outputs():
    config = json.loads(CONFIG.read_text(encoding="utf-8"))
    fonts = [font_build.build_font(spec, spec.get("ranges", config["character_ranges"]),
                                   CONFIG.parent)
             for spec in config["fonts"]]
    names = [font.name for font in fonts]
    header = font_build.formatted(font_build.header_source(names), STYLE)
    source = font_build.formatted(font_build.fonts_source(fonts), STYLE)
    source = source.replace('#include "fonts/fonts.h"', '#include "fosios/fonts.h"')
    source = source.replace('#include "core/resident.h"\n\n', "")
    source = source.replace("ECHO_RESIDENT ", "")
    return {SOURCE: source, HEADER: header}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="fail if the committed fonts differ from a fresh build")
    arguments = parser.parse_args()
    outputs = fosios_outputs()
    if arguments.check:
        stale = [path for path, text in outputs.items()
                 if not path.exists() or path.read_text(encoding="utf-8") != text]
        for path in stale:
            print(f"stale: {path.relative_to(ROOT)}")
        return 1 if stale else 0
    for path, text in outputs.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
