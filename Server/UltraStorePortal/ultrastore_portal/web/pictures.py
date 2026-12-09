"""The store's pictures in a page ({% load portal_pictures %}): never the
uploaded file, the AVIF and WebP variants store/pictures.py wrote, chosen by
the browser for the slot the layout gives the picture.

    {% picture app.icon_picture "64px" class="app-icon" width=64 height=64 %}
    {% picture shot.picture strip=340 small=220 alt="Screenshot" n=forloop.counter %}
    <a {% zoom shot.picture %}>...</a>

`picture` writes a <picture> with an AVIF and a WebP <source> (`srcset` in
widths, the `sizes` given) and the WebP closest above the slot as the
<img>: a fixed slot takes `sizes` ("64px", "(min-width: 992px) 600px,
100vw"); a strip of pictures of one height takes `strip` (and `small`, the
height under 800 px, portal.css) and works the width out of the picture's
own shape. `zoom` is a link's attributes for the detail view: the largest
WebP as the href - what a browser without the script opens - and the
srcsets portal.js's viewer shows, the picture at the window's size.

Version: 0.1.0
"""

from __future__ import annotations

from django import template
from django.utils.html import format_html, format_html_join

register = template.Library()

# portal.css's breakpoint for the strip's smaller height.
NARROW = "(max-width: 800px)"


@register.simple_tag
def picture(pic, sizes: str = "", *, strip: int = 0, small: int = 0, alt: str = "", n: int = 0, width: int = 0,
            height: int = 0, lazy: bool = True, **attrs) -> str:
    if not pic:
        return ""
    if n:
        alt = f"{alt} {n}".strip()   # "Screenshot 2": a template's filters cannot add a number to a text
    css = attrs.pop("class", "")
    slot = 0   # the slot's width at 1x, for the <img>'s own file
    if strip and pic.aspect:
        wide = round(strip * pic.aspect)
        narrow = round((small or strip) * pic.aspect)
        sizes = f"{NARROW} {narrow}px, {wide}px" if small else f"{wide}px"
        width, height, slot = wide, strip, wide
    elif not width and pic.width:
        width, height = pic.width, pic.height
    if not slot:
        slot = width or 0
        if sizes.endswith("px") and sizes[:-2].isdigit():
            slot = int(sizes[:-2])
    sizes = sizes or "100vw"
    sources = format_html_join("", '<source type="image/{}" srcset="{}" sizes="{}">',
                               ((fmt, pic.srcset(fmt), sizes) for fmt in ("avif", "webp") if pic.of(fmt)))
    img_attrs = {"src": pic.best(slot) if slot else pic.best(0), "alt": alt}
    if css:
        img_attrs["class"] = css
    if width and height:
        img_attrs["width"], img_attrs["height"] = width, height
    img_attrs["loading"] = "lazy" if lazy else "eager"
    img_attrs["decoding"] = "async"
    for key, value in attrs.items():
        img_attrs[key.replace("_", "-")] = value
    img = format_html("<img{}>", format_html_join("", ' {}="{}"', img_attrs.items()))
    if not sources:
        return img
    return format_html('<picture class="pic">{}{}</picture>', sources, img)


@register.simple_tag
def zoom(pic) -> str:
    """A link's attributes that open the picture in the detail view."""
    if not pic:
        return ""
    data = {"href": pic.largest("webp"), "data-zoom": ""}
    for fmt in ("avif", "webp"):
        if pic.of(fmt):
            data[f"data-zoom-{fmt}"] = pic.srcset(fmt)
    if pic.width and pic.height:
        data["data-zoom-width"], data["data-zoom-height"] = pic.width, pic.height
    return format_html_join(" ", '{}="{}"', data.items())


@register.simple_tag
def picture_url(pic, width: int = 0) -> str:
    """One file of the picture, the WebP at least `width` wide (the widest
    without): an og:image, a video's poster."""
    if not pic:
        return ""
    return pic.best(width) if width else pic.largest("webp")

