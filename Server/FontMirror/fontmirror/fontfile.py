"""What a font file is, read from its bytes: no font library needed.

The mirror admits a file only when it is what every platform installs - an
sfnt font with TrueType or CFF outlines (.ttf, .otf), or a collection of them
(.ttc, .otc) - and its table directory is whole. That is also what the
client's UltraCanvasUserFonts accepts, so nothing is published that an
install would then refuse. The character map is read for the preview: which
characters the font draws, so a preview of its name is not drawn in boxes.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass, field

__all__ = ["FontFileError", "SfntInfo", "inspect_font", "codepoints"]

_SINGLE = {b"\x00\x01\x00\x00": "TrueType", b"true": "TrueType", b"OTTO": "OpenType"}
_REFUSED = {b"wOFF": "WOFF", b"wOF2": "WOFF2", b"\x80\x01": "Type 1", b"%!PS": "Type 1"}


class FontFileError(ValueError):
    """The bytes are not a font the mirror publishes."""


@dataclass
class SfntInfo:
    outlines: str                     # "TrueType" or "OpenType" (CFF)
    collection: bool = False
    face_count: int = 1
    tables: dict = field(default_factory=dict)   # the first face's tables: tag -> (offset, length)

    @property
    def variable(self) -> bool:
        return "fvar" in self.tables


def _table_directory(data: bytes, offset: int) -> tuple[str, dict]:
    if offset + 12 > len(data):
        raise FontFileError("the table directory is cut off")
    version = data[offset:offset + 4]
    outlines = _SINGLE.get(version)
    if not outlines:
        raise FontFileError("not a TrueType or OpenType font")
    (count,) = struct.unpack_from(">H", data, offset + 4)
    if count == 0 or offset + 12 + 16 * count > len(data):
        raise FontFileError("the table directory is cut off")
    tables = {}
    for i in range(count):
        tag, _checksum, table_offset, length = struct.unpack_from(">4sIII", data, offset + 12 + 16 * i)
        if table_offset + length > len(data):
            raise FontFileError("the table %r reaches past the end of the file" % tag.decode("latin-1"))
        tables[tag.decode("latin-1")] = (table_offset, length)
    for required in ("cmap", "head", "name"):
        if required not in tables:
            raise FontFileError("the %s table is missing" % required)
    if "glyf" not in tables and "CFF " not in tables and "CFF2" not in tables:
        raise FontFileError("the font has no outlines")
    return outlines, tables


def inspect_font(data: bytes) -> SfntInfo:
    """The font's kind and its first face's tables; FontFileError when the
    bytes are not a font the mirror publishes."""
    magic = data[:4]
    for prefix, name in _REFUSED.items():
        if magic.startswith(prefix):
            raise FontFileError("a %s font; only TrueType and OpenType are published" % name)
    if magic == b"ttcf":
        if len(data) < 12:
            raise FontFileError("the collection header is cut off")
        (count,) = struct.unpack_from(">I", data, 8)
        if count == 0 or 12 + 4 * count > len(data):
            raise FontFileError("the collection header is cut off")
        offsets = struct.unpack_from(">%dI" % count, data, 12)
        outlines, tables = _table_directory(data, offsets[0])
        for other in offsets[1:]:
            _table_directory(data, other)
        return SfntInfo(outlines=outlines, collection=True, face_count=count, tables=tables)
    outlines, tables = _table_directory(data, 0)
    return SfntInfo(outlines=outlines, tables=tables)


def _format4(data: bytes, at: int, out: set) -> None:
    (seg_x2,) = struct.unpack_from(">H", data, at + 6)
    count = seg_x2 // 2
    ends = struct.unpack_from(">%dH" % count, data, at + 14)
    starts = struct.unpack_from(">%dH" % count, data, at + 16 + seg_x2)
    deltas = struct.unpack_from(">%dh" % count, data, at + 16 + 2 * seg_x2)
    range_at = at + 16 + 3 * seg_x2
    ranges = struct.unpack_from(">%dH" % count, data, range_at)
    for i in range(count):
        start, end = starts[i], ends[i]
        if start == 0xFFFF:
            continue
        for code in range(start, end + 1):
            if ranges[i] == 0:
                glyph = (code + deltas[i]) & 0xFFFF
            else:
                where = range_at + 2 * i + ranges[i] + 2 * (code - start)
                if where + 2 > len(data):
                    continue
                (glyph,) = struct.unpack_from(">H", data, where)
                if glyph:
                    glyph = (glyph + deltas[i]) & 0xFFFF
            if glyph:
                out.add(code)


def _format12(data: bytes, at: int, out: set) -> None:
    (groups,) = struct.unpack_from(">I", data, at + 12)
    for i in range(groups):
        start, end, glyph = struct.unpack_from(">III", data, at + 16 + 12 * i)
        if end - start > 0x10FFFF:
            raise FontFileError("a character map group that is too long")
        for code in range(start, end + 1):
            if glyph + (code - start):
                out.add(code)


def codepoints(data: bytes, info: SfntInfo | None = None) -> set:
    """The Unicode characters the (first) face maps to a glyph."""
    info = info or inspect_font(data)
    offset, length = info.tables["cmap"]
    try:
        (count,) = struct.unpack_from(">H", data, offset + 2)
        best = None
        for i in range(count):
            platform, encoding, sub = struct.unpack_from(">HHI", data, offset + 4 + 8 * i)
            (fmt,) = struct.unpack_from(">H", data, offset + sub)
            unicode_table = platform == 0 or (platform == 3 and encoding in (1, 10))
            if not unicode_table or fmt not in (4, 12):
                continue
            # The full repertoire (format 12) over the BMP-only one.
            rank = 2 if fmt == 12 else 1
            if not best or rank > best[0]:
                best = (rank, fmt, offset + sub)
        result: set = set()
        if best:
            (_rank, fmt, at) = best
            if fmt == 4:
                _format4(data, at, result)
            else:
                _format12(data, at, result)
        return result
    except struct.error as error:
        raise FontFileError("the character map is cut off") from error
