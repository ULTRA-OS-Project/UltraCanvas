#!/usr/bin/env python3
"""Installs one program's picture into an icon theme, in the menu's sizes.

    install-icon.py <picture.png> <theme folder> <icon name>
"""
import sys
from pathlib import Path

from PIL import Image


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    picture = Image.open(sys.argv[1]).convert("RGBA")
    # A square, or a menu that scales to one squashes the picture.
    side = max(picture.size)
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.alpha_composite(picture, ((side - picture.width) // 2, (side - picture.height) // 2))
    for size in (16, 24, 32, 48, 64, 128, 256):
        folder = Path(sys.argv[2]) / f"{size}x{size}" / "apps"
        folder.mkdir(parents=True, exist_ok=True)
        square.resize((size, size), Image.LANCZOS).save(folder / f"{sys.argv[3]}.png", optimize=True)


if __name__ == "__main__":
    main()
