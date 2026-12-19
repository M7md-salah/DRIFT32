#!/usr/bin/env python3
"""Check or update the ESP32-embedded copy of the V0.1 web game."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
INDEX_PATH = ROOT / "V0.1" / "Web" / "index.html"
GAME_PATH = ROOT / "V0.1" / "Web" / "game.js"
SKETCH_PATH = ROOT / "V0.1" / "Hardware Code" / "sketch_dec19b" / "sketch_dec19b.ino"

START_MARKER = 'const char PAGE[] PROGMEM = R"HTML('
END_MARKER = ')HTML";'


def embedded_page() -> str:
    sketch = SKETCH_PATH.read_text()
    start = sketch.index(START_MARKER) + len(START_MARKER)
    end = sketch.index(END_MARKER, start)
    return sketch[start:end]


def standalone_page() -> str:
    index = INDEX_PATH.read_text()
    game = GAME_PATH.read_text()
    if not index.endswith("\n"):
        index += "\n"
    if not game.endswith("\n"):
        game += "\n"
    return index.replace(
        '<script src="./game.js"></script>',
        '<script>\n' + game + '</script>',
    )


def update_sketch(page: str) -> None:
    sketch = SKETCH_PATH.read_text()
    start = sketch.index(START_MARKER) + len(START_MARKER)
    end = sketch.index(END_MARKER, start)
    SKETCH_PATH.write_text(sketch[:start] + page + sketch[end:])


def main() -> int:
    write = "--write" in sys.argv
    if write:
        update_sketch(standalone_page())
        print("Embedded web page updated from V0.1/Web.")
        return 0

    if embedded_page() == standalone_page():
        print("V0.1 web sources are synchronized.")
        return 0

    print("V0.1 web sources differ. Run: python3 tools/check_web_sync.py --write")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
