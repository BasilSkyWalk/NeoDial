"""Render NeoDial's own Inter sizes with the engine's font builder."""

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "engine" / "tools"))

font_build = __import__("font_build")

CONFIG = ROOT / "assets" / "fonts.json"
FACES = ROOT / "engine" / "assets" / "fonts"
STYLE = ROOT / ".clang-format"
SOURCE = ROOT / "src" / "neodial" / "fonts.c"
HEADER = ROOT / "src" / "neodial" / "include" / "neodial" / "fonts.h"
WINDOW_SOURCE = ROOT / "src" / "neodial" / "window_fonts.c"
WINDOW_HEADER = ROOT / "src" / "neodial" / "include" / "neodial" / "window_fonts.h"
RESIDENT_BITMAPS = ("NEODIAL_REGULAR_10",)
WINDOW_FONTS = ("NEODIAL_MEDIUM_15", "NEODIAL_MEDIUM_24")
WINDOW_PREAMBLE = ('#include "neodial/window_fonts.h"\n\n#include <stdint.h>\n\n'
                   '#include "core/resident.h"\n\n')


def window_name(prefix):
    return "WINDOW_FONT_" + prefix.removeprefix("NEODIAL_")


def split_window_fonts(source):
    """Moves the window fonts' bitmaps and Font records into the faces window's own file."""
    blocks = []
    for prefix in WINDOW_FONTS:
        start = source.index(f"static const uint8_t {prefix}_BITMAP[]")
        record = source.index(f"const Font FONT_{prefix} = {{", start)
        end = source.index("};\n", record) + len("};\n")
        block = source[start:end]
        source = source[:start] + source[end:]
        block = block.replace(f"static const uint8_t {prefix}_BITMAP[]",
                              f"ECHO_NP_FACES_DATA static const uint8_t {prefix}_BITMAP[]")
        block = block.replace(f"const Font FONT_{prefix} = {{",
                              f"ECHO_NP_FACES_DATA const Font {window_name(prefix)} = {{")
        blocks.append(block)
    while "\n\n\n" in source:
        source = source.replace("\n\n\n", "\n\n")
    return source.rstrip("\n") + "\n", WINDOW_PREAMBLE + "\n".join(blocks)


def window_header():
    lines = ["#pragma once", "", '#include "gfx/font.h"', ""]
    lines += [f"extern const Font {window_name(prefix)};" for prefix in WINDOW_FONTS]
    return "\n".join(lines) + "\n"


def main_header(header):
    for prefix in WINDOW_FONTS:
        header = header.replace(f"extern const Font FONT_{prefix};\n", "")
    return header.replace('#include "gfx/font.h"\n',
                          '#include "neodial/window.h"\n#include "gfx/font.h"\n')


def neodial_outputs():
    config = json.loads(CONFIG.read_text(encoding="utf-8"))
    fonts = [font_build.build_font(spec, config["character_ranges"], FACES)
             for spec in config["fonts"]]
    names = [font.name for font in fonts]
    header = font_build.formatted(font_build.header_source(names), STYLE)
    source = font_build.formatted(font_build.fonts_source(fonts), STYLE)
    source = source.replace('#include "fonts/fonts.h"', '#include "neodial/fonts.h"')
    source = source.replace("ECHO_RESIDENT static const uint8_t", "static const uint8_t")
    for prefix in RESIDENT_BITMAPS:
        source = source.replace(f"static const uint8_t {prefix}_BITMAP[]",
                                f"ECHO_RESIDENT static const uint8_t {prefix}_BITMAP[]")
    source, window = split_window_fonts(source)
    return {SOURCE: font_build.formatted(source, STYLE),
            HEADER: font_build.formatted(main_header(header), STYLE),
            WINDOW_SOURCE: font_build.formatted(window, STYLE),
            WINDOW_HEADER: font_build.formatted(window_header(), STYLE)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="fail if the committed fonts differ from a fresh build")
    arguments = parser.parse_args()
    outputs = neodial_outputs()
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
