"""The preview strip of a family: its name drawn in its own regular style.

FontFinder's grid shows these before it has downloaded a single font, so
the first screen fills at once. Each is a PNG of black glyphs on a
transparent background (greyscale with alpha), drawn at twice its logical
height for HiDPI screens; the client tints it to the theme's text colour.
A font that cannot draw its own name (a font for one script, whose name is
in Latin letters) shows a few of its own letters instead, so no preview is
a row of boxes.

Needs Pillow (`pip install fontmirror[previews]`); without it the mirror is
built without previews and the client draws the name in its interface font.
"""

from __future__ import annotations

import io
import unicodedata

__all__ = ["available", "preview_text", "render_preview", "LOGICAL_HEIGHT", "SCALE"]

LOGICAL_HEIGHT = 40        # logical pixels the client draws the strip at
SCALE = 2                  # drawn at twice that, for HiDPI
MAX_LOGICAL_WIDTH = 480    # a very long name is cut at the end

try:  # pragma: no cover - which branch runs depends on the machine
    from PIL import Image, ImageDraw, ImageFont
except ImportError:  # pragma: no cover
    Image = ImageDraw = ImageFont = None


def available() -> bool:
    return Image is not None


def preview_text(name: str, covered: set) -> str:
    """The family's name when the font draws all of it; else up to eight of
    the font's own letters beyond Latin, the script it is made for."""
    if all(ch.isspace() or ord(ch) in covered for ch in name):
        return name
    letters = sorted(code for code in covered
                     if code > 0x024F and unicodedata.category(chr(code)).startswith("L"))
    if not letters:
        return name
    # The script with the most letters in the font: its first eight.
    by_block: dict = {}
    for code in letters:
        by_block.setdefault(code >> 7, []).append(code)
    block = max(by_block.values(), key=len)
    return "".join(chr(code) for code in block[:8])


def render_preview(font_path: str, text: str) -> tuple[bytes, int, int]:
    """The PNG bytes, and the logical width and height the client draws it at."""
    if not available():
        raise RuntimeError("Pillow is not installed")
    height = LOGICAL_HEIGHT * SCALE
    size = int(height * 0.62)
    font = ImageFont.truetype(font_path, size)
    left, top, right, bottom = font.getbbox(text)
    ascent, descent = font.getmetrics()
    padding = 4 * SCALE
    width = min(right - min(left, 0) + 2 * padding, MAX_LOGICAL_WIDTH * SCALE)
    width = max(width, height)
    image = Image.new("LA", (width, height), (0, 0))
    draw = ImageDraw.Draw(image)
    # The line's box centred vertically, by the font's own ascent and descent.
    baseline_top = (height - (ascent + descent)) // 2
    draw.text((padding - min(left, 0), baseline_top), text, font=font, fill=(0, 255))
    out = io.BytesIO()
    image.save(out, format="PNG", optimize=True)
    return out.getvalue(), (width + SCALE - 1) // SCALE, LOGICAL_HEIGHT
