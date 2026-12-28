#!/usr/bin/env python3
"""Makes the pictures the branding packages install, from the project's own.

    make-artwork.py <artwork folder> <output folder>

The artwork folder holds copies of media/ files (Distro/build-packages.sh puts
them there): logo.png (the logo with its name, for a dark ground), emblem.png
(the logo alone) and wallpapers/*.jpg. Written:

    icons/<size>/distributor-logo.png   the logo on a square, for the icon theme
    plymouth/logo.png track.png light.png
    grub/background.png selected_{w,c,e}.png terminal_c.png
    calamares/logo.png welcome.png slide-*.jpg
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

RED = (193, 18, 31)
GROUND = (31, 32, 35)


def fitted(image, width, height):
    """The whole image inside width x height, on a transparent ground."""
    copy = image.copy()
    copy.thumbnail((width, height), Image.LANCZOS)
    canvas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    canvas.alpha_composite(copy, ((width - copy.width) // 2, (height - copy.height) // 2))
    return canvas


def on_light(logo):
    """The logo for a light page: its white letters in the dark of the ground."""
    copy = logo.copy()
    pixels = copy.load()
    for y in range(copy.height * 78 // 100, copy.height):
        for x in range(copy.width):
            red, green, blue, alpha = pixels[x, y]
            if alpha and min(red, green, blue) > 90 and max(red, green, blue) - min(red, green, blue) < 40:
                pixels[x, y] = GROUND + (alpha,)
    return copy


def covering(image, width, height):
    """The image filling width x height, its edges cut."""
    scale = max(width / image.width, height / image.height)
    size = (round(image.width * scale), round(image.height * scale))
    copy = image.resize(size, Image.LANCZOS)
    left, top = (size[0] - width) // 2, (size[1] - height) // 2
    return copy.crop((left, top, left + width, top + height))


def menu_background(logo, width, height):
    """A dark ground with the logo in its upper half."""
    ground = Image.new("RGB", (width, height), GROUND)
    glow = Image.new("RGB", (width, height), GROUND)
    draw = ImageDraw.Draw(glow)
    radius = height // 3
    centre = (width // 2, int(height * 0.28))
    draw.ellipse([centre[0] - radius, centre[1] - radius, centre[0] + radius, centre[1] + radius], fill=(72, 20, 26))
    glow = glow.filter(ImageFilter.GaussianBlur(height // 7))
    ground = Image.blend(ground, glow, 0.8)
    mark = fitted(logo, int(width * 0.26), int(height * 0.30))
    ground.paste(mark, (centre[0] - mark.width // 2, centre[1] - mark.height // 2), mark)
    return ground


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, target = Path(sys.argv[1]), Path(sys.argv[2])
    logo = Image.open(source / "logo.png").convert("RGBA")
    emblem = Image.open(source / "emblem.png").convert("RGBA")
    wallpapers = sorted((source / "wallpapers").glob("*.jpg"))
    if not wallpapers:
        sys.exit("make-artwork.py: no wallpapers in " + str(source / "wallpapers"))

    for size in (16, 22, 24, 32, 48, 64, 128, 256):
        folder = target / "icons" / str(size)
        folder.mkdir(parents=True, exist_ok=True)
        fitted(emblem, size, size).save(folder / "distributor-logo.png")

    plymouth = target / "plymouth"
    plymouth.mkdir(parents=True, exist_ok=True)
    fitted(logo, 480, 294).save(plymouth / "logo.png")
    Image.new("RGBA", (320, 3), (128, 128, 128, 90)).save(plymouth / "track.png")
    light = Image.new("RGBA", (96, 3), (0, 0, 0, 0))
    for x in range(light.width):
        strength = 1 - abs(x - light.width / 2) / (light.width / 2)
        for y in range(light.height):
            light.putpixel((x, y), RED + (int(255 * strength),))
    light.save(plymouth / "light.png")

    grub = target / "grub"
    grub.mkdir(parents=True, exist_ok=True)
    menu_background(logo, 1920, 1080).save(grub / "background.png", optimize=True)
    bar = Image.new("RGBA", (20, 38), (0, 0, 0, 0))
    ImageDraw.Draw(bar).rounded_rectangle([0, 0, 39, 37], radius=8, fill=(163, 11, 18, 235))
    bar.crop((0, 0, 10, 38)).save(grub / "selected_w.png")
    bar.crop((10, 0, 12, 38)).save(grub / "selected_c.png")
    bar.crop((0, 0, 10, 38)).transpose(Image.FLIP_LEFT_RIGHT).save(grub / "selected_e.png")
    Image.new("RGBA", (4, 4), (20, 21, 23, 240)).save(grub / "terminal_c.png")

    calamares = target / "calamares"
    calamares.mkdir(parents=True, exist_ok=True)
    fitted(emblem, 256, 256).save(calamares / "logo.png")
    fitted(on_light(logo), 512, 312).save(calamares / "welcome.png")
    for number, path in enumerate(wallpapers, 1):
        slide = covering(Image.open(path).convert("RGB"), 960, 540)
        ImageEnhance.Brightness(slide).enhance(0.62).save(calamares / f"slide-{number}.jpg", quality=88)


if __name__ == "__main__":
    main()
