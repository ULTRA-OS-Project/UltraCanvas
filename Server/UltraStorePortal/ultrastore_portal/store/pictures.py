"""The store's pictures as the pages and the catalog publish them: never the
uploaded file, always WebP and AVIF at the sizes the layouts show.

An icon, a screenshot or a shop's picture is converted when it is saved
(App.save, Screenshot.save, ProductImage.save call `prepare`):

- the upload itself is replaced by a **WebP master** beside it - the same
  name with `.webp` - oriented, in sRGB, without metadata, fitted into the
  kind's largest size, `max_size(kind)` (lossless for an icon, quality 90
  otherwise), and the PNG or JPEG that came in is removed: nothing under
  media/ is a PNG;
- the **variants** are written beside the master, `<stem>-<width>.avif` and
  `<stem>-<width>.webp` (the master itself is the widest WebP), at the
  widths of `widths(kind, ...)`: the slots the pages draw the picture in, at
  1x and 2x, and for a screenshot and a shop's picture the **detail view** a
  click opens, whose largest file is the master. Never wider than the
  master: a smaller upload gives the sizes it has, and its own width once;
- what was written is kept on the record (`icon_variants`, `variants`):
  `{"of": master name, "width", "height", "files": [{"format", "width",
  "height", "name"}]}`, smallest first. A record whose `of` is not its
  file's name is converted again, so `manage.py pictures` converts what was
  uploaded before this existed.

AVIF is written when this Pillow has it (Pillow 11.2 and later wheels);
WebP always. A picture that does not decode keeps its file and gets no
variants: the pages then show the file as it is.

Version: 0.1.1 - the catalog says a variant's height
Version: 0.1.0
"""

from __future__ import annotations

import io
import logging
from dataclasses import dataclass

from django.core.files.base import ContentFile
from django.core.files.storage import default_storage

log = logging.getLogger(__name__)

ICON, SHOT, PICTURE = "icon", "shot", "picture"

# The largest size of a kind, the box the master is fitted into (never
# enlarged): an icon is never shown above 640 px (a shop's cover in its
# hero at 2x), so 1024 x 1024; a screenshot's or a shop picture's detail
# view is the settings' MAX_PICTURE_WIDTH x MAX_PICTURE_HEIGHT, by default
# 1920 x 1440 - a full-HD window filled, a portrait picture no taller than
# a large window shows it.
ICON_MAX = (1024, 1024)


def max_size(kind: str) -> tuple[int, int]:
    if kind == ICON:
        return ICON_MAX
    from django.conf import settings
    return (int(getattr(settings, "MAX_PICTURE_WIDTH", 1920)), int(getattr(settings, "MAX_PICTURE_HEIGHT", 1440)))

# The slots (static/portal/portal.css), each at 1x and 2x:
#   icon     48 (console lists), 64 (cards), 72 (basket, gallery thumbs),
#            96 (the console's listing), 160 (an app's page), a shop's card
#            cover (~300) and hero (~520)
#   shot     the strip on an app's page: 340 px high, 220 under 800 px; the
#            console's thumbnails 130 high; the front page's hero ~600 wide;
#            the detail view 1280 and 1920 wide (within max_size)
#   picture  a product's gallery: the thumbs 72, the main picture ~520 wide,
#            the detail view
ICON_WIDTHS = (48, 64, 72, 96, 128, 144, 160, 192, 320, 480, 640, 1024)
SHOT_HEIGHTS = (130, 220, 260, 340, 440, 680)
SHOT_WIDTHS = (640, 960, 1280, 1920)
PICTURE_WIDTHS = (72, 144, 320, 480, 640, 960, 1280, 1920)

# Two widths closer than this are one file: the larger serves both.
CLOSE = 0.06

AVIF_QUALITY = 60
WEBP_QUALITY = 82
MASTER_QUALITY = 90


def has_avif() -> bool:
    try:
        from PIL import features
        return bool(features.check("avif"))
    except Exception:   # an old Pillow without the check
        return False


def formats() -> tuple[str, ...]:
    """The formats written, the one the browser prefers first."""
    return ("avif", "webp") if has_avif() else ("webp",)


def widths(kind: str, width: int, height: int) -> list[int]:
    """The variant widths of a picture of this kind and size, ascending, none
    above its own width, which is always one of them."""
    if width <= 0 or height <= 0:
        return []
    if kind == ICON:
        wanted = set(ICON_WIDTHS)
    elif kind == SHOT:
        wanted = {round(h * width / height) for h in SHOT_HEIGHTS} | set(SHOT_WIDTHS)
    else:
        wanted = set(PICTURE_WIDTHS)
    out = sorted(w for w in wanted if 0 < w < width) + [width]
    # Close widths are one: walking down from the largest, a width within
    # CLOSE of the one kept above it is dropped.
    kept: list[int] = []
    for w in reversed(out):
        if kept and w >= kept[-1] * (1 - CLOSE):
            continue
        kept.append(w)
    return sorted(kept)


def _stem(name: str) -> str:
    return name.rsplit(".", 1)[0] if "." in name.rsplit("/", 1)[-1] else name


def _normalise(image, kind: str):
    """Upright, sRGB, RGB or RGBA (alpha only where a pixel uses it)."""
    from PIL import Image, ImageOps
    image = ImageOps.exif_transpose(image)
    icc = image.info.get("icc_profile")
    if icc:
        try:
            from PIL import ImageCms
            source = ImageCms.ImageCmsProfile(io.BytesIO(icc))
            target = ImageCms.createProfile("sRGB")
            mode = "RGBA" if image.mode in ("RGBA", "LA", "PA") or "transparency" in image.info else "RGB"
            image = ImageCms.profileToProfile(image.convert(mode), source, target, outputMode=mode)
        except Exception:   # a broken profile: the pixels as they are
            pass
    if image.mode in ("P", "LA", "PA", "L", "I", "I;16", "F", "CMYK", "YCbCr", "1"):
        has_alpha = image.mode in ("LA", "PA") or "transparency" in image.info
        image = image.convert("RGBA" if has_alpha else "RGB")
    if image.mode == "RGBA":
        lowest, _ = image.getchannel("A").getextrema()
        if lowest == 255:
            image = image.convert("RGB")
    if kind != ICON and image.mode == "RGBA":
        # A screenshot or a product shown on white: a transparent corner is white.
        flat = Image.new("RGB", image.size, "white")
        flat.paste(image, mask=image.getchannel("A"))
        image = flat
    image.info.pop("icc_profile", None)
    image.info.pop("exif", None)
    return image


def _encode(image, fmt: str, *, lossless: bool = False, quality: int = WEBP_QUALITY) -> bytes:
    out = io.BytesIO()
    if fmt == "webp":
        if lossless:
            image.save(out, "WEBP", lossless=True, quality=100, method=6)
        else:
            image.save(out, "WEBP", quality=quality, method=5)
    else:
        image.save(out, "AVIF", quality=AVIF_QUALITY, speed=6)
    return out.getvalue()


def _fit(image, box: tuple[int, int]):
    """The picture fitted into the box, its shape kept; a smaller one as it is."""
    from PIL import Image
    scale = min(1.0, box[0] / image.width, box[1] / image.height)
    if scale >= 1.0:
        return image
    size = (max(1, round(image.width * scale)), max(1, round(image.height * scale)))
    return image.resize(size, Image.LANCZOS)


def _resize(image, width: int):
    from PIL import Image
    if width >= image.width:
        return image
    height = max(1, round(image.height * width / image.width))
    return image.resize((width, height), Image.LANCZOS)


def _write(name: str, data: bytes) -> str:
    if default_storage.exists(name):
        default_storage.delete(name)
    return default_storage.save(name, ContentFile(data))


def current(field, record) -> bool:
    """Whether the record describes the field's file as it is now."""
    return bool(field) and isinstance(record, dict) and record.get("of") == field.name and bool(record.get("files"))


def convert(field, kind: str, remaster: bool = True) -> dict:
    """The field's file as a WebP master and its variants; the field names
    the master afterwards (unsaved). Returns the record to keep, {} when
    the file does not decode. A picture replaced keeps its files, as an
    upload always did: a catalog a store fetched before may name them.
    `remaster` False keeps a master that is a WebP already as it is (the
    variants made again, the master not encoded a second time)."""
    from PIL import Image
    name = field.name
    try:
        with default_storage.open(name, "rb") as f:
            data = f.read()
        image = Image.open(io.BytesIO(data))
        image.load()
    except Exception as error:   # missing, or not a picture Pillow reads
        log.warning("picture %s: not converted (%s)", name, error)
        return {}
    image = _normalise(image, kind)
    image = _fit(image, max_size(kind))
    stem = _stem(name)
    lossless = kind == ICON
    if not remaster and name.lower().endswith(".webp") and image.size == Image.open(io.BytesIO(data)).size:
        master = name
    else:
        master = _write(stem + ".webp", _encode(image, "webp", lossless=lossless, quality=MASTER_QUALITY))
    if master != name and default_storage.exists(name):
        default_storage.delete(name)   # the upload itself is never published
    field.name = master
    stem = _stem(master)
    files = []
    for width in widths(kind, image.width, image.height):
        scaled = _resize(image, width)
        for fmt in formats():
            if fmt == "webp" and width == image.width:
                written = master   # the master is the widest WebP: not written twice
            else:
                written = _write(f"{stem}-{width}.{fmt}", _encode(scaled, fmt, lossless=lossless and fmt == "webp"))
            files.append({"format": fmt, "width": scaled.width, "height": scaled.height, "name": written})
    return {"of": master, "width": image.width, "height": image.height, "files": files}


def remove_files(record) -> None:
    """The variants a record names, removed from the storage."""
    if not isinstance(record, dict):
        return
    for item in record.get("files") or []:
        name = item.get("name")
        if name:
            try:
                default_storage.delete(name)
            except Exception:   # already gone
                pass


def prepare(instance, field_name: str, record_name: str, kind: str, remaster: bool = True) -> bool:
    """Converts the instance's picture when its record does not describe it
    and stores the result with an update (no second save). True when
    something was written."""
    field = getattr(instance, field_name)
    record = getattr(instance, record_name)
    if not field or current(field, record):
        return False
    new = convert(field, kind, remaster=remaster)
    if not new:
        return False
    setattr(instance, record_name, new)
    type(instance).objects.filter(pk=instance.pk).update(**{field_name: field.name, record_name: new})
    return True


@dataclass(frozen=True)
class Variant:
    format: str
    width: int
    height: int
    url: str


class Picture:
    """A picture as a page draws it: the files by format, the size, the
    fallback. Without a record (a picture that did not decode, one not
    converted yet) it is the file alone."""

    def __init__(self, field, record) -> None:
        self.field = field
        self.record = record if current(field, record) else None
        self.variants: list[Variant] = []
        if self.record:
            for item in self.record["files"]:
                self.variants.append(Variant(item["format"], int(item["width"]), int(item["height"]),
                                             default_storage.url(item["name"])))

    def __bool__(self) -> bool:
        return bool(self.field)

    @property
    def url(self) -> str:
        return self.field.url if self.field else ""

    @property
    def width(self) -> int:
        return int(self.record["width"]) if self.record else 0

    @property
    def height(self) -> int:
        return int(self.record["height"]) if self.record else 0

    @property
    def aspect(self) -> float:
        return self.width / self.height if self.width and self.height else 0.0

    def of(self, fmt: str) -> list[Variant]:
        return [v for v in self.variants if v.format == fmt]

    def srcset(self, fmt: str) -> str:
        return ", ".join(f"{v.url} {v.width}w" for v in self.of(fmt))

    def best(self, width: int, fmt: str = "webp") -> str:
        """The smallest file of the format at least `width` wide, else the
        widest; the file itself without variants."""
        items = self.of(fmt)
        if not items:
            return self.url
        for v in items:
            if v.width >= width:
                return v.url
        return items[-1].url

    def largest(self, fmt: str = "webp") -> str:
        items = self.of(fmt)
        return items[-1].url if items else self.url

    def catalog(self) -> list[dict]:
        """The catalog's variant list: format, width, height (a page made
        from the catalog keeps the picture's place), url (relative to the
        storage's URL; the caller makes it absolute)."""
        return [{"format": v.format, "width": v.width, "height": v.height, "url": v.url} for v in self.variants]
