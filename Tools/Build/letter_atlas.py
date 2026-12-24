# /// script
# requires-python = ">=3.10"
# dependencies = ["Pillow==12.2.0"]
# ///
"""Bake the ASCII coverage texture used by Geo::text."""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

TYPE_DIR = Path(__file__).resolve().parents[2] / "Content" / "SourceArt" / "Type"
WIDTH, HEIGHT = 64, 96
COLUMNS, ROWS = 16, 8
BASELINE = 74
PADDING = 4
SCALE = 8


def render_cell(font: ImageFont.FreeTypeFont, char: str) -> Image.Image:
    # Allow overhangs and wide glyphs before fitting the fixed advance.
    source = Image.new("L", (2 * WIDTH * SCALE, HEIGHT * SCALE))
    ImageDraw.Draw(source).text(
        (WIDTH * SCALE, BASELINE * SCALE), char, font=font, fill=255, anchor="ms"
    )
    left, top, right, bottom = source.getbbox()
    if top < PADDING * SCALE or bottom > (HEIGHT - PADDING) * SCALE:
        raise ValueError(f"Insufficient vertical padding for {char!r}")

    # Geo::text draws a 0.58 aspect quad. Recover the face's proportions
    # and tighten the spacing while retaining a gutter on wide letters.
    width = min(round((right - left) * 1.28 / SCALE), WIDTH - 2 * PADDING)
    ink = source.resize(
        (width, HEIGHT), Image.Resampling.BOX, box=(left, 0, right, source.height)
    )
    # Shift the heavier stem of asymmetric letters towards the cell center.
    offset = {"F": 2, "L": 2, "P": 2, "r": 2, "J": -2, "j": -3, "1": -2}
    cell = Image.new("L", (WIDTH, HEIGHT))
    cell.paste(ink, ((WIDTH - width) // 2 + offset.get(char, 0), 0))
    return cell


def main() -> None:
    font = ImageFont.truetype(
        TYPE_DIR / "Nightspan.ttf", 87 * SCALE, layout_engine=ImageFont.Layout.BASIC
    )
    atlas = Image.new("L", (WIDTH * COLUMNS, HEIGHT * ROWS))
    # Leave the controls, space and DEL black.
    for code in range(33, 127):
        row, column = divmod(code, COLUMNS)
        atlas.paste(render_cell(font, chr(code)), (column * WIDTH, row * HEIGHT))
    atlas.convert("RGB").save(TYPE_DIR / "Letters.png")


if __name__ == "__main__":
    main()
