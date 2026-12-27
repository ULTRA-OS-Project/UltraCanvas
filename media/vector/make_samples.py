#!/usr/bin/env python3
"""
Writes three of the drawings under media/vector. Re-run to regenerate:

    python3 media/vector/make_samples.py

All three are the project's own work, drawn here line by line, so the demo and
the packages that carry media/ may be published anywhere. None of them is
written by the framework's own exporters: a reader tried only on files its own
writer made proves nothing.

    AI/lighthouse.ai               A4 line art kept the way Illustrator keeps
                                   it with "Create PDF Compatible File" off: a
                                   valid PDF whose page draws nothing, and the
                                   artwork in the /AIPrivateData streams (the
                                   first plain, the second hexadecimal over
                                   zlib). Three layers, every path stroked and
                                   none filled.
    DXF/cable-stayed-bridge.dxf    AutoCAD 2004 DXF of LWPOLYLINEs (bulges
                                   among them) and LINEs, 120 m long and
                                   declared in metres: too large for a page at
                                   its real size, too small to take the metres
                                   for points.
    DWG/bicycle.dwg                AutoCAD 2000 DWG in millimetres: a WHEEL
                                   block inserted twice, LINEs, CIRCLEs, ARCs
                                   and LWPOLYLINEs. Everything round the
                                   entities (header variables, tables,
                                   dictionaries, layouts) is that of
                                   Tests/DataFormats/cad-test-document.r2000.dwg;
                                   the entities, the block, the object map and
                                   the checksums are written here.

Standard library only, and the same bytes on every run. What the readers must
make of the files is asserted in Tests/AIReaderTest.cpp and
Tests/DWGReaderTest.cpp.
"""
import binascii
import math
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DWG_SKELETON = os.path.join(HERE, "..", "..", "Tests", "DataFormats",
                            "cad-test-document.r2000.dwg")


# ===== THE LIGHTHOUSE (.ai) =====

A4 = (595, 842)
KAPPA = 0.5522847498        # a quarter circle as one Bezier

INK = (0.16, 0.20, 0.28)
RED = (0.78, 0.20, 0.18)
SEA = (0.10, 0.42, 0.62)
SUN = (0.90, 0.58, 0.10)
CLOUD = (0.48, 0.56, 0.66)
GRASS = (0.25, 0.50, 0.25)


class AiLayer:
    """Paths in Illustrator's art language. Coordinates are given from the
    bottom left of the page; the art has its origin at the top left, with y
    running down as negative numbers."""

    def __init__(self, name):
        self.name = name
        self.lines = []

    def path(self, colour, start, *segments, width=1.2, closed=False):
        def pair(x, y):
            return f"{x:.3f} {y - A4[1]:.3f}"
        out = self.lines
        out.append("0 XR")
        out.append("%.3f %.3f %.3f XA" % colour)
        out.append(f"1 J\n1 j\n4 M\n{width:g} w\n[]0 d")
        out.append(pair(*start) + " m")
        for s in segments:
            if len(s) == 2:
                out.append(pair(*s) + " L")
            else:
                out.append(" ".join(pair(s[i], s[i + 1]) for i in (0, 2, 4)) + " C")
        out.append("s" if closed else "S")

    def ellipse(self, colour, cx, cy, rx, ry, **kw):
        kx, ky = rx * KAPPA, ry * KAPPA
        self.path(colour, (cx + rx, cy),
                  (cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry),
                  (cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy),
                  (cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry),
                  (cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy), closed=True, **kw)

    def group(self, draw):
        self.lines.append("u")
        draw()
        self.lines.append("U")


def draw_sky():
    sky = AiLayer("Sky")

    def sun():
        sky.ellipse(SUN, 466, 716, 44, 44, width=1.6)
        for i in range(14):
            a = 2 * math.pi * i / 14
            c, s = math.cos(a), math.sin(a)
            r0, r1 = 54, 84 if i % 2 else 70
            bend = 5
            sky.path(SUN, (466 + r0 * c, 716 + r0 * s),
                     (466 + (r0 + 8) * c - bend * s, 716 + (r0 + 8) * s + bend * c,
                      466 + (r1 - 8) * c + bend * s, 716 + (r1 - 8) * s - bend * c,
                      466 + r1 * c, 716 + r1 * s), width=1.6)

    def cloud(x, y, k):
        sky.path(CLOUD, (x, y),
                 (x - 22 * k, y, x - 24 * k, y + 26 * k, x - 2 * k, y + 26 * k),
                 (x, y + 50 * k, x + 38 * k, y + 52 * k, x + 44 * k, y + 34 * k),
                 (x + 60 * k, y + 48 * k, x + 86 * k, y + 38 * k, x + 82 * k, y + 20 * k),
                 (x + 98 * k, y + 16 * k, x + 94 * k, y, x + 78 * k, y),
                 (x, y), closed=True)
        sky.path(CLOUD, (x + 12 * k, y + 14 * k),
                 (x + 18 * k, y + 24 * k, x + 32 * k, y + 24 * k, x + 38 * k, y + 14 * k), width=0.8)

    def gull(x, y, k):
        sky.path(INK, (x - 16 * k, y + 5 * k),
                 (x - 10 * k, y + 12 * k, x - 3 * k, y + 9 * k, x, y),
                 (x + 3 * k, y + 9 * k, x + 10 * k, y + 12 * k, x + 16 * k, y + 5 * k))

    sky.group(sun)
    for spot in ((64, 742, 1.0), (300, 772, 0.75), (430, 560, 0.85)):
        sky.group(lambda spot=spot: cloud(*spot))
    for spot in ((330, 726, 1.0), (366, 744, 0.7), (306, 750, 0.6), (92, 690, 0.8), (124, 708, 0.6)):
        gull(*spot)
    return sky


def draw_sea():
    sea = AiLayer("Sea")
    for row in range(9):
        y = 40 + row * 21 + row * row * 0.45
        length = 46 - 3 * row
        end = 571 if row < 4 else 571 - 4 * row
        start = 346 + (row * 11) % 26 - 6 * min(row, 6)
        segments = []
        px = start
        while px + length <= end:
            h = 5.5 - 0.4 * row
            segments.append((px + length * 0.3, y + h, px + length * 0.35, y + h, px + length / 2, y))
            segments.append((px + length * 0.65, y - h, px + length * 0.7, y - h, px + length, y))
            px += length
        sea.path(SEA, (start, y), *segments, width=1.4 - 0.08 * row)

    def boat():
        x, y = 438, 252
        sea.path(INK, (x - 52, y + 14), (x - 40, y - 14, x + 34, y - 14, x + 58, y + 18),
                 (x + 20, y + 11, x - 20, y + 10, x - 52, y + 14), closed=True, width=1.6)
        sea.path(INK, (x - 44, y + 4), (x - 16, y, x + 22, y, x + 49, y + 6), width=0.8)
        sea.path(INK, (x, y + 12), (x, y + 132), width=1.8)
        sea.path(RED, (x + 5, y + 122), (x + 22, y + 92, x + 40, y + 52, x + 52, y + 28),
                 (x + 36, y + 22, x + 18, y + 22, x + 5, y + 24), closed=True)
        sea.path(INK, (x - 5, y + 112), (x - 20, y + 86, x - 34, y + 54, x - 42, y + 28),
                 (x - 30, y + 23, x - 16, y + 23, x - 5, y + 24), closed=True)
        for k in (0.35, 0.6, 0.82):
            top = y + 24 + (122 - 24) * k
            wide = 47 * (1 - k)
            sea.path(RED, (x + 5, top), (x + 5 + wide * 0.4, top - 3, x + 5 + wide * 0.8, top - 2,
                                         x + 5 + wide, top + 2), width=0.7)
        sea.path(RED, (x, y + 132), (x + 8, y + 138, x + 14, y + 126, x + 24, y + 132),
                 (x + 14, y + 122, x + 8, y + 130, x, y + 124), closed=True, width=1)

    sea.group(boat)
    return sea


def draw_land():
    land = AiLayer("Lighthouse")
    land.path(INK, (0, 226), (60, 238, 96, 262, 150, 262), (220, 264, 262, 256, 284, 236),
              (296, 214, 288, 196, 306, 170), (318, 140, 300, 120, 322, 92), (330, 70, 322, 52, 336, 30),
              width=1.8)
    for x, y, w in ((262, 206, 26), (270, 168, 30), (284, 126, 24), (240, 180, 20), (292, 84, 22)):
        land.path(INK, (x, y), (x + w * 0.3, y - 8, x + w * 0.5, y + 3, x + w, y - 10), width=0.9)
    for x, y in ((14, 230), (34, 233), (140, 262), (236, 260), (268, 248)):
        for lean in (-6, 0, 6):
            land.path(GRASS, (x + lean / 3, y), (x + lean / 3, y + 6, x + lean / 2, y + 9, x + lean, y + 13),
                      width=0.9)

    # The tower tapers from 34 to 20 half-widths; a level line on it is the
    # front half of an ellipse.
    cx, foot, top = 184, 262, 572

    def half(y):
        return 34 - 14 * (y - foot) / (top - foot)

    def level(y, colour, width=1.2):
        w = half(y)
        d = w * 0.24
        land.path(colour, (cx - w, y), (cx - w * 0.6, y - d, cx + w * 0.6, y - d, cx + w, y), width=width)

    def tower():
        land.path(INK, (cx - 34, foot), (cx - 27, 360, cx - 22, 470, cx - 20, top), width=1.8)
        land.path(INK, (cx + 34, foot), (cx + 27, 360, cx + 22, 470, cx + 20, top), width=1.8)
        level(foot, INK, 1.8)
        for i in range(6):
            level(foot + 26 + i * 48, RED, 1.6)
            level(foot + 50 + i * 48, RED, 1.6)
        for y in (352, 448, 540):
            land.path(INK, (cx - 5, y - 9), (cx - 5, y + 4), (cx - 5, y + 12, cx + 5, y + 12, cx + 5, y + 4),
                      (cx + 5, y - 9), closed=True, width=1)
        land.path(INK, (cx - 9, foot - 7), (cx - 9, foot + 14),
                  (cx - 9, foot + 28, cx + 9, foot + 28, cx + 9, foot + 14), (cx + 9, foot - 7), width=1.4)
        land.ellipse(INK, cx + 5, foot + 6, 1.3, 1.3, width=0.8)

    def lantern():
        land.ellipse(INK, cx, top, 32, 8, width=1.6)
        land.ellipse(INK, cx, top + 20, 32, 8, width=1)
        for i in range(9):
            a = math.pi + math.pi * i / 8
            x, y = cx + 32 * math.cos(a), top + 8 * math.sin(a)
            land.path(INK, (x, y), (x, y + 20), width=0.8)
        for x in (-16, -5.5, 5.5, 16):
            land.path(INK, (cx + x, top + 12), (cx + x, top + 52), width=1.2)
        land.path(INK, (cx - 16, top + 52), (cx - 10, top + 48, cx + 10, top + 48, cx + 16, top + 52))
        land.path(RED, (cx - 22, top + 54), (cx - 18, top + 82, cx + 18, top + 82, cx + 22, top + 54),
                  (cx + 12, top + 48, cx - 12, top + 48, cx - 22, top + 54), closed=True, width=1.6)
        land.ellipse(RED, cx, top + 80, 4, 4)
        land.path(INK, (cx, top + 84), (cx, top + 100), width=1.4)
        land.ellipse(SUN, cx, top + 33, 5, 8, width=1.4)
        for a, b, c, d in ((24, 38, 172, 96), (24, 34, 176, 62), (24, 29, 172, 26),
                           (-24, 38, -160, 90), (-24, 34, -166, 58), (-24, 29, -160, 24)):
            land.path(SUN, (cx + a, top + b),
                      (cx + a + (c - a) * 0.35, top + b + (d - b) * 0.25,
                       cx + a + (c - a) * 0.7, top + b + (d - b) * 0.65, cx + c, top + d), width=0.9)

    def cottage():
        land.path(INK, (52, 244), (52, 286), (70, 289, 100, 289, 128, 286), (128, 262), width=1.5)
        land.path(RED, (44, 284), (66, 318), (80, 321, 100, 321, 114, 318), (136, 284),
                  (104, 290, 74, 290, 44, 284), closed=True, width=1.5)
        for x in (62, 104):
            land.path(INK, (x, 260), (x, 276), (x + 5, 278, x + 9, 278, x + 14, 276), (x + 14, 260),
                      closed=True, width=1)
        land.path(INK, (83, 254), (83, 274), (83, 283, 97, 283, 97, 274), (97, 257), width=1.2)
        land.path(INK, (100, 320), (100, 336), (103, 337, 107, 337, 110, 336), (110, 319), width=1.2)
        for x, k in ((102, 1.0), (105, 1.3), (108, 1.6)):       # smoke
            land.path(CLOUD, (x, 342), (x - 9 * k, 354, x + 11 * k, 362, x + 2, 374),
                      (x - 7 * k, 386, x + 13 * k, 394, x + 5 * k, 408), width=1)

    land.group(tower)
    land.group(lantern)
    land.group(cottage)
    return land


def write_ai(path):
    layers = [draw_sky(), draw_sea(), draw_land()]
    head = "\n".join([
        "%!PS-Adobe-3.0",
        "%%Creator:Adobe Illustrator (TM) 15.000000 Written by media/vector/make_samples.py",
        "%%Title:Lighthouse",
        "%%CreationDate:",
        "%%Canvassize:16383",
        "%%BoundingBox:0 0 595 842",
        "%%DocumentProcessColors: Cyan Magenta Yellow Black",
        "%AI3_ColorUsage: Color",
        f"%AI3_Cropmarks:0 0 {A4[0]} -{A4[1]}",
        f"%AI3_TileBox:0 0 {A4[0]} -{A4[1]}",
        "%AI3_TemplateBox:297 -421 297 -421",
        "%AI3_DocumentPreview: None",
        f"%AI5_ArtSize: {A4[0]} {A4[1]} ",
        f"%AI5_NumLayers: {len(layers)}",
        "%AI5_FileFormat 2.0",
        "%AI9_ColorModel: 1",
        "%AI12_CMSettings: 00.MS",
    ]) + "\n"
    art = ["%%EndComments", "%%BeginProlog", "%%EndProlog", "%%BeginSetup", "%%EndSetup"]
    for i, layer in enumerate(layers):
        art += ["%AI5_BeginLayer", f"1 1 1 1 0 0 {i} 0 0 0 Lb", f"({layer.name}) Ln"]
        art += layer.lines
        art += ["LB", "%AI5_EndLayer--"]
    art += ["%%PageTrailer", "gsave annotatepage grestore showpage", "%%Trailer", "%%EOF"]
    body = "\n".join(art) + "\n"

    def stream(data, extra=""):
        return b"<<%s /Length %d >>\nstream\n" % (extra.encode(), len(data)) + data + b"\nendstream"

    squeezed = binascii.hexlify(zlib.compress(body.encode("ascii"), 9)).upper()
    squeezed = b"\n".join(squeezed[i:i + 120] for i in range(0, len(squeezed), 120)) + b">"
    objects = [
        b"<< /Type /Catalog /Pages 2 0 R >>",
        b"<< /Type /Pages /Kids [4 0 R] /Count 1 >>",
        b"<< /Title (Lighthouse) /Creator (UltraCanvas media/vector/make_samples.py) >>",
        b"<< /Type /Page /Parent 2 0 R /Contents 5 0 R /MediaBox [0 0 595 842] /Resources << >>"
        b" /PieceInfo << /Illustrator 6 0 R >> >>",
        # The whole page: it draws nothing.
        stream(b"q 1 0 0 1 0 0 cm Q"),
        b"<< /Private 7 0 R >>",
        b"<< /AIMetaData 9 0 R /AIPrivateData1 10 0 R /AIPrivateData2 8 0 R"
        b" /CreatorVersion 15 /ContainerVersion 9 /RoundtripVersion 15 /NumBlock 2 >>",
        stream(squeezed, " /Filter [/ASCIIHexDecode /FlateDecode]"),
        stream(head.encode("ascii")),
        stream(head.encode("ascii")),
    ]
    out = bytearray(b"%PDF-1.5\n%\xe2\xe3\xcf\xd3\n")
    offsets = []
    for number, data in enumerate(objects, 1):
        offsets.append(len(out))
        out += b"%d 0 obj\n" % number + data + b"\nendobj\n"
    xref = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objects) + 1)
    out += b"".join(b"%010d 00000 n \n" % o for o in offsets)
    out += (b"trailer\n<< /Size %d /Root 1 0 R /Info 3 0 R >>\nstartxref\n%d\n%%%%EOF\n"
            % (len(objects) + 1, xref))
    with open(path, "wb") as f:
        f.write(out)
    paths = sum(line in ("s", "S") for layer in layers for line in layer.lines)
    print(f"{os.path.basename(path)}: {len(out)} bytes, {paths} paths on {len(layers)} layers")


# ===== THE BRIDGE (.dxf) =====

class Dxf:
    """The tags of an AutoCAD 2004 DXF with a model space of LINEs and
    LWPOLYLINEs."""

    def __init__(self):
        self.entities = []
        self.next_handle = 0x100
        self.points = []
        self.counts = {}

    def handle(self):
        self.next_handle += 1
        return f"{self.next_handle:X}"

    def begin(self, kind, layer, subclass):
        self.counts[kind] = self.counts.get(kind, 0) + 1
        self.entities += [(0, kind), (5, self.handle()), (330, "1F"), (100, "AcDbEntity"), (8, layer),
                          (100, subclass)]

    def line(self, layer, a, b):
        self.begin("LINE", layer, "AcDbLine")
        self.entities += [(10, a[0]), (20, a[1]), (30, 0.0), (11, b[0]), (21, b[1]), (31, 0.0)]
        self.points += [a, b]

    def polyline(self, layer, points, closed=False):
        """points: (x, y) or (x, y, bulge to the next)."""
        self.begin("LWPOLYLINE", layer, "AcDbPolyline")
        self.entities += [(90, len(points)), (70, 1 if closed else 0), (43, 0.0)]
        for p in points:
            self.entities += [(10, p[0]), (20, p[1])]
            if len(p) > 2 and p[2]:
                self.entities.append((42, p[2]))
        self.points += [(p[0], p[1]) for p in points]

    def rectangle(self, layer, x0, y0, x1, y1):
        self.polyline(layer, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], closed=True)

    def write(self, path, layers):
        x0, x1 = min(p[0] for p in self.points), max(p[0] for p in self.points)
        y0, y1 = min(p[1] for p in self.points), max(p[1] for p in self.points)
        tags = [(0, "SECTION"), (2, "HEADER"), (9, "$ACADVER"), (1, "AC1018"), (9, "$DWGCODEPAGE"),
                (3, "ANSI_1252"), (9, "$INSUNITS"), (70, 6), (9, "$MEASUREMENT"), (70, 1),
                (9, "$EXTMIN"), (10, x0), (20, y0), (30, 0.0), (9, "$EXTMAX"), (10, x1), (20, y1), (30, 0.0),
                (9, "$HANDSEED"), (5, f"{self.next_handle + 0x100:X}"), (0, "ENDSEC"),
                (0, "SECTION"), (2, "CLASSES"), (0, "ENDSEC"),
                (0, "SECTION"), (2, "TABLES")]

        def table(name, handle, records, subclass=None):
            nonlocal tags
            tags += [(0, "TABLE"), (2, name), (5, handle), (330, "0"), (100, "AcDbSymbolTable"), (70, len(records))]
            if subclass:
                tags.append((100, subclass))
            for record_handle, record_class, body in records:
                code = 105 if name == "DIMSTYLE" else 5
                tags += [(0, name), (code, record_handle), (330, handle), (100, "AcDbSymbolTableRecord"),
                         (100, record_class)] + body
            tags.append((0, "ENDTAB"))

        width, height = x1 - x0, y1 - y0
        table("VPORT", "8", [("29", "AcDbViewportTableRecord", [
            (2, "*Active"), (70, 0), (10, 0.0), (20, 0.0), (11, 1.0), (21, 1.0),
            (12, (x0 + x1) / 2), (22, (y0 + y1) / 2), (13, 0.0), (23, 0.0), (14, 1.0), (24, 1.0),
            (15, 1.0), (25, 1.0), (16, 0.0), (26, 0.0), (36, 1.0), (17, 0.0), (27, 0.0), (37, 0.0),
            (40, height * 1.1), (41, width / height), (42, 50.0), (43, 0.0), (44, 0.0), (50, 0.0), (51, 0.0)])])
        table("LTYPE", "5", [(h, "AcDbLinetypeTableRecord", [
            (2, n), (70, 0), (3, d), (72, 65), (73, 0), (40, 0.0)])
            for h, n, d in (("14", "ByBlock", ""), ("15", "ByLayer", ""), ("16", "Continuous", "Solid line"))])
        table("LAYER", "2", [("10", "AcDbLayerTableRecord", [
            (2, "0"), (70, 0), (62, 7), (6, "Continuous"), (370, -3), (390, "F")])] +
            [(f"{0x40 + i:X}", "AcDbLayerTableRecord", [
                (2, n), (70, 0), (62, colour), (6, "Continuous"), (370, weight), (390, "F")])
             for i, (n, colour, weight) in enumerate(layers)])
        table("STYLE", "3", [("11", "AcDbTextStyleTableRecord", [
            (2, "Standard"), (70, 0), (40, 0.0), (41, 1.0), (50, 0.0), (71, 0), (42, 2.5), (3, "txt"), (4, "")])])
        table("VIEW", "6", [])
        table("UCS", "7", [])
        table("APPID", "9", [("12", "AcDbRegAppTableRecord", [(2, "ACAD"), (70, 0)])])
        table("DIMSTYLE", "A", [("27", "AcDbDimStyleTableRecord", [(2, "Standard"), (70, 0)])],
              "AcDbDimStyleTable")
        spaces = (("1F", "20", "21", "*Model_Space", "22", 0), ("1B", "1C", "1D", "*Paper_Space", "1E", 1))
        table("BLOCK_RECORD", "1", [(record, "AcDbBlockTableRecord", [(2, name), (340, layout)])
                                    for record, _, _, name, layout, _ in spaces])
        tags += [(0, "ENDSEC"), (0, "SECTION"), (2, "BLOCKS")]
        for record, block, end, name, _, paper in spaces:
            space = [(67, 1)] if paper else []
            tags += [(0, "BLOCK"), (5, block), (330, record), (100, "AcDbEntity")] + space + [
                (8, "0"), (100, "AcDbBlockBegin"), (2, name), (70, 0), (10, 0.0), (20, 0.0), (30, 0.0),
                (3, name), (1, ""), (0, "ENDBLK"), (5, end), (330, record), (100, "AcDbEntity")] + space + [
                (8, "0"), (100, "AcDbBlockEnd")]
        tags += [(0, "ENDSEC"), (0, "SECTION"), (2, "ENTITIES")] + self.entities + [(0, "ENDSEC")]
        tags += [(0, "SECTION"), (2, "OBJECTS"),
                 (0, "DICTIONARY"), (5, "C"), (330, "0"), (100, "AcDbDictionary"), (281, 1),
                 (3, "ACAD_GROUP"), (350, "D"), (3, "ACAD_LAYOUT"), (350, "1A"),
                 (3, "ACAD_PLOTSTYLENAME"), (350, "E"),
                 (0, "DICTIONARY"), (5, "D"), (330, "C"), (100, "AcDbDictionary"), (281, 1),
                 (0, "ACDBDICTIONARYWDFLT"), (5, "E"), (330, "C"), (100, "AcDbDictionary"), (281, 1),
                 (3, "Normal"), (350, "F"), (100, "AcDbDictionaryWithDefault"), (340, "F"),
                 (0, "ACDBPLACEHOLDER"), (5, "F"), (330, "E"),
                 (0, "DICTIONARY"), (5, "1A"), (330, "C"), (100, "AcDbDictionary"), (281, 1),
                 (3, "Layout1"), (350, "1E"), (3, "Model"), (350, "22")]
        for record, _, _, _, layout, paper in spaces:
            tags += [(0, "LAYOUT"), (5, layout), (330, "1A"), (100, "AcDbPlotSettings"), (1, ""),
                     (2, "none_device"), (4, ""), (6, ""), (40, 0.0), (41, 0.0), (42, 0.0), (43, 0.0),
                     (44, 0.0), (45, 0.0), (46, 0.0), (47, 0.0), (48, 0.0), (49, 0.0), (140, 0.0), (141, 0.0),
                     (142, 1.0), (143, 1.0), (70, 688 if paper else 1712), (72, 0), (73, 0), (74, 5), (7, ""),
                     (75, 16), (147, 1.0), (148, 0.0), (149, 0.0), (100, "AcDbLayout"),
                     (1, "Layout1" if paper else "Model"), (70, 1), (71, paper), (10, 0.0), (20, 0.0),
                     (11, 12.0), (21, 9.0), (12, 0.0), (22, 0.0), (32, 0.0), (14, 0.0), (24, 0.0), (34, 0.0),
                     (15, 0.0), (25, 0.0), (35, 0.0), (146, 0.0), (13, 0.0), (23, 0.0), (33, 0.0),
                     (16, 1.0), (26, 0.0), (36, 0.0), (17, 0.0), (27, 1.0), (37, 0.0), (76, 0), (330, record)]
        tags += [(0, "ENDSEC"), (0, "EOF")]

        def text(value):
            return repr(round(value, 6)) if isinstance(value, float) else str(value)
        with open(path, "w", encoding="ascii", newline="\r\n") as f:
            f.write("".join(f"{code:3d}\n{text(value)}\n" for code, value in tags))
        counts = ", ".join(f"{n} {kind}s" for kind, n in sorted(self.counts.items()))
        print(f"{os.path.basename(path)}: {os.path.getsize(path)} bytes, {counts}, "
              f"{width:.1f} x {height:.1f} m")


def write_dxf(path):
    d = Dxf()
    length, deck, depth = 120.0, 12.0, 2.4
    towers = (36.0, 84.0)

    # The deck: road slab, and a truss under it with a panel every 3 m.
    d.rectangle("Deck", 0.0, deck, length, deck + 0.5)
    d.line("Deck", (0.0, deck - depth), (length, deck - depth))
    panels = 40
    for i in range(panels + 1):
        x = length * i / panels
        d.line("Deck", (x, deck), (x, deck - depth))
        if i < panels:
            step = length / panels
            lo, hi = (deck - depth, deck) if i % 2 else (deck, deck - depth)
            d.line("Deck", (x, lo), (x + step, hi))
    d.polyline("Railing", [(0.0, deck + 1.6), (length, deck + 1.6)])
    d.polyline("Railing", [(0.0, deck + 1.1), (length, deck + 1.1)])
    for i in range(81):
        x = length * i / 80
        d.line("Railing", (x, deck + 0.5), (x, deck + 1.6))

    # Two towers, and eleven cables from each to either side.
    for x in towers:
        d.polyline("Towers", [(x - 2.0, -4.0), (x + 2.0, -4.0), (x + 0.9, 45.0), (x + 0.6, 47.0, 1.0),
                              (x - 0.6, 47.0), (x - 0.9, 45.0)], closed=True)
        d.polyline("Towers", [(x - 1.1, -2.0), (x + 1.1, -2.0), (x + 0.45, 27.0), (x - 0.45, 27.0)], closed=True)
        d.rectangle("Towers", x - 4.5, -7.0, x + 4.5, -4.0)
        for k in range(6):
            d.rectangle("Towers", x - 4.1 + k * 1.5, -13.0, x - 3.4 + k * 1.5, -7.0)
        for k in range(8):
            y = 28.5 + 2.0 * k
            d.line("Towers", (x - 0.85, y), (x + 0.85, y))
        for side in (-1, 1):
            for k in range(11):
                anchor = (x + side * (5.0 + 1.75 * k * (1.0 if side * (x - 60) < 0 else 1.7)), deck + 0.5)
                d.line("Cables", (x + side * 0.7, 29.0 + 1.5 * k), anchor)

    # The banks with their abutments, the river bed and the water.
    d.polyline("Ground", [(-9.0, deck + 0.4), (0.0, deck + 0.4), (0.0, 7.5), (3.5, 7.5), (6.0, 4.0, -0.08),
                          (14.0, -2.0, 0.1), (28.0, -7.5, 0.06), (60.0, -9.5, 0.06), (92.0, -7.5, 0.1),
                          (106.0, -2.0, -0.08), (114.0, 4.0), (116.5, 7.5), (120.0, 7.5), (120.0, deck + 0.4),
                          (129.0, deck + 0.4)])
    for x0, x1 in ((0.0, 3.5), (116.5, 120.0)):
        d.rectangle("Ground", x0, 5.5, x1, deck - depth)
    for row, (x0, x1) in enumerate(((13.0, 107.0), (17.0, 103.0), (24.0, 96.0))):
        n = 24 - 4 * row
        w = (x1 - x0) / n
        d.polyline("Water", [(x0 + i * w, -1.0 * row, 0.35 if i % 2 else -0.35) for i in range(n)] +
                   [(x1, -1.0 * row)])

    # A lamp every 12 m, a bus, two cars, a barge and trees on the banks.
    for i in range(10):
        x = 6.0 + 12.0 * i
        d.polyline("Lamps", [(x, deck + 0.5), (x, deck + 6.0, -0.414214), (x + 0.8, deck + 6.8),
                             (x + 1.8, deck + 6.8)])
        d.rectangle("Lamps", x + 1.4, deck + 6.5, x + 2.2, deck + 6.75)

    def wheel(cx, cy, r):
        d.polyline("Traffic", [(cx - r, cy, 1.0), (cx + r, cy, 1.0)], closed=True)

    road = deck + 0.5
    d.polyline("Traffic", [(54.0, road + 0.5), (65.6, road + 0.5), (65.6, road + 2.9, 0.414214),
                           (65.2, road + 3.3), (54.4, road + 3.3, 0.414214), (54.0, road + 2.9)], closed=True)
    for k in range(6):
        d.rectangle("Traffic", 54.6 + k * 1.75, road + 1.7, 56.1 + k * 1.75, road + 2.9)
    wheel(56.6, road + 0.5, 0.5)
    wheel(63.2, road + 0.5, 0.5)
    for x in (20.0, 96.0):
        d.polyline("Traffic", [(x, road + 0.35), (x + 4.2, road + 0.35), (x + 4.2, road + 0.9, 0.2),
                               (x + 3.3, road + 1.05), (x + 2.6, road + 1.6, 0.1), (x + 1.2, road + 1.6),
                               (x + 0.5, road + 1.0, 0.2), (x, road + 0.85)], closed=True)
        wheel(x + 0.9, road + 0.35, 0.35)
        wheel(x + 3.3, road + 0.35, 0.35)
    d.polyline("Boats", [(47.0, 1.6), (49.0, -1.2, 0.1), (69.0, -1.2, 0.15), (73.0, 2.2), (70.0, 1.6)], closed=True)
    d.rectangle("Boats", 49.5, 1.6, 54.0, 4.6)
    d.rectangle("Boats", 50.2, 3.0, 51.4, 4.0)
    d.rectangle("Boats", 52.0, 3.0, 53.2, 4.0)
    for k in range(4):
        d.rectangle("Boats", 56.0 + 3.2 * k, 1.6, 58.9 + 3.2 * k, 3.2)
    d.line("Boats", (51.75, 4.6), (51.75, 7.4))
    for x in (-7.0, -3.5, 122.5, 126.5):
        d.line("Trees", (x, deck + 0.4), (x, deck + 3.0))
        d.polyline("Trees", [(x - 1.6, deck + 4.0, -0.7), (x - 0.9, deck + 5.8, -0.7), (x + 0.9, deck + 5.8, -0.7),
                             (x + 1.6, deck + 4.0, -0.7), (x, deck + 3.0, -0.7)], closed=True)

    d.write(path, [("Deck", 5, 35), ("Railing", 8, 13), ("Towers", 1, 50), ("Cables", 7, 13),
                   ("Ground", 34, 35), ("Water", 4, 18), ("Lamps", 40, 18), ("Traffic", 6, 18),
                   ("Boats", 30, 25), ("Trees", 3, 18)])


# ===== THE BICYCLE (.dwg) =====

def crc16(data, seed=0xC0C1):
    crc = seed
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


class Bits:
    """The DWG bit codes, by their names in the Open Design Specification."""

    def __init__(self):
        self.bits = []

    def B(self, v):
        self.bits.append(1 if v else 0)

    def BB(self, v):
        self.bits += [v >> 1 & 1, v & 1]

    def RC(self, v):
        self.bits += [v >> i & 1 for i in range(7, -1, -1)]

    def raw(self, data):
        for byte in data:
            self.RC(byte)

    def RL(self, v):
        self.raw(struct.pack("<I", v))

    def RD(self, v):
        self.raw(struct.pack("<d", v))

    def BS(self, v):
        if v in (0, 256):
            self.BB(2 if v == 0 else 3)
        elif 0 < v < 256:
            self.BB(1)
            self.RC(v)
        else:
            self.BB(0)
            self.raw(struct.pack("<H", v))

    def BL(self, v):
        if 0 <= v < 256:
            self.BB(1 if v else 2)
            if v:
                self.RC(v)
        else:
            self.BB(0)
            self.RL(v)

    def BD(self, v):
        if v in (0.0, 1.0):
            self.BB(1 if v else 2)
        else:
            self.BB(0)
            self.RD(v)

    def DD(self, v, default):
        if v == default:
            self.BB(0)
        else:
            self.BB(3)
            self.RD(v)

    def T(self, s):
        self.BS(len(s))
        self.raw(s.encode("ascii"))

    def H(self, code, value):
        data = value.to_bytes((value.bit_length() + 7) // 8, "big")
        self.RC(code << 4 | len(data))
        self.raw(data)

    def bytes(self):
        padded = self.bits + [0] * (-len(self.bits) % 8)
        return bytes(int("".join(map(str, padded[i:i + 8])), 2) for i in range(0, len(padded), 8))


def dwg_object(kind, handle, data, handles):
    """One object of the R2000 object section: size, data, handles, CRC."""
    lead = Bits()
    lead.BS(kind)
    rest = Bits()
    rest.H(0, handle)
    rest.BS(0)                      # no extended data
    rest.bits += data.bits
    out = Bits()
    out.bits += lead.bits
    out.RL(len(lead.bits) + 32 + len(rest.bits))     # where the handles begin
    out.bits += rest.bits
    for code, value in handles:
        out.H(code, value)
    body = out.bytes()
    record = struct.pack("<H", len(body)) + body
    return record + struct.pack("<H", crc16(record))


# The skeleton's objects these entities hang on.
DWG_BLOCK_CONTROL, DWG_MODEL_SPACE, DWG_PAPER_SPACE = 0x118, 0x100, 0x101
DWG_MODEL_BLOCK, DWG_MODEL_ENDBLK, DWG_LAYER = 0x119, 0x11A, 0x10F
DWG_TEST_ENTITIES = range(0x102, 0x107)              # left out here

# A line weight (hundredths of a millimetre) is stored as its place in this list.
DWG_LINE_WEIGHTS = [0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158,
                    200, 211]
DWG_BYLAYER_WEIGHT = 29


class DwgSpace:
    """The entities of a block, or of model space, chained in order."""

    def __init__(self, owner, model):
        self.owner, self.model = owner, model
        self.items = []             # (type, colour, line weight, writer, handles)

    def line(self, a, b, colour=7, weight=25):
        def body(w):
            w.B(1)                  # z is 0 at both ends
            w.RD(a[0])
            w.DD(b[0], a[0])
            w.RD(a[1])
            w.DD(b[1], a[1])
            w.B(1)
            w.B(1)
        self.items.append((19, colour, weight, body, []))

    def circle(self, c, r, colour=7, weight=25):
        def body(w):
            for v in (c[0], c[1], 0.0, r):
                w.BD(v)
            w.B(1)
            w.B(1)
        self.items.append((18, colour, weight, body, []))

    def arc(self, c, r, start, end, colour=7, weight=25):
        def body(w):
            for v in (c[0], c[1], 0.0, r):
                w.BD(v)
            w.B(1)
            w.B(1)
            w.BD(math.radians(start))
            w.BD(math.radians(end))
        self.items.append((17, colour, weight, body, []))

    def polyline(self, points, closed=False, colour=7, weight=25):
        """points: (x, y) or (x, y, bulge to the next)."""
        bulges = [p[2] if len(p) > 2 else 0.0 for p in points]

        def body(w):
            w.BS((512 if closed else 0) | (16 if any(bulges) else 0))
            w.BL(len(points))
            if any(bulges):
                w.BL(len(points))
            w.RD(points[0][0])
            w.RD(points[0][1])
            for p, q in zip(points, points[1:]):
                w.DD(q[0], p[0])
                w.DD(q[1], p[1])
            if any(bulges):
                for bulge in bulges:
                    w.BD(bulge)
        self.items.append((77, colour, weight, body, []))

    def insert(self, block, at, rotation, colour=256):
        def body(w):
            for v in (at[0], at[1], 0.0):
                w.BD(v)
            w.BB(3)                 # scale 1, 1, 1
            w.BD(math.radians(rotation))
            for v in (0.0, 0.0, 1.0):
                w.BD(v)
            w.B(0)                  # no attributes
        self.items.append((7, colour, None, body, [(5, block)]))

    def tube(self, a, b, width, colour, weight=70):
        """A frame tube from the side: two parallel lines."""
        dx, dy = b[0] - a[0], b[1] - a[1]
        n = math.hypot(dx, dy)
        ox, oy = -dy / n * width / 2, dx / n * width / 2
        self.line((a[0] + ox, a[1] + oy), (b[0] + ox, b[1] + oy), colour, weight)
        self.line((a[0] - ox, a[1] - oy), (b[0] - ox, b[1] - oy), colour, weight)

    def write(self, objects, first):
        """Puts the entities into `objects` under the handles from `first`
        on; returns the last one's."""
        last = first + len(self.items) - 1
        for i, (kind, colour, weight, body, extra) in enumerate(self.items):
            handle = first + i
            objects[handle] = dwg_entity(kind, handle, body, extra, None if self.model else self.owner,
                                         colour, weight, 0 if handle == first else handle - 1,
                                         0 if handle == last else handle + 1)
        return last


def dwg_entity(kind, handle, body, extra, owner, colour=256, weight=None, before=0, after=0):
    data = Bits()
    data.B(0)                       # no preview
    data.BB(2 if owner is None else 0)
    data.BL(0)                      # no reactors
    data.B(0)                       # the neighbours are in the handles
    data.BS(colour)
    data.BD(1.0)
    data.BB(0)
    data.BB(0)
    data.BS(0)
    data.RC(DWG_BYLAYER_WEIGHT if weight is None else DWG_LINE_WEIGHTS.index(weight))
    body(data)
    handles = [] if owner is None else [(4, owner)]
    handles += [(3, 0), (4, before), (4, after), (5, DWG_LAYER)] + extra
    return dwg_object(kind, handle, data, handles)


def dwg_block_header(handle, name, block, endblk, first, last, inserts=()):
    data = Bits()
    data.BL(0)
    data.T(name)
    data.B(1)
    data.BS(0)
    for _ in range(6):              # not xref-dependent, anonymous, with attributes, xref, overlaid, loaded
        data.B(0)
    for _ in range(3):
        data.BD(0.0)
    data.T("")
    for _ in inserts:
        data.RC(1)
    data.RC(0)
    data.T("")
    data.BL(0)
    handles = [(4, DWG_BLOCK_CONTROL), (3, 0), (5, 0), (3, block), (4, first), (4, last), (3, endblk)]
    handles += [(4, h) for h in inserts] + [(5, 0)]
    return dwg_object(49, handle, data, handles)


def draw_wheel(owner):
    wheel = DwgSpace(owner, model=False)
    wheel.circle((0, 0), 340.0, 250, 100)        # tyre
    wheel.circle((0, 0), 314.0, 250, 50)
    wheel.circle((0, 0), 304.0, 8, 35)           # rim
    wheel.circle((0, 0), 296.0, 8, 25)
    wheel.circle((0, 0), 24.0, 8, 50)            # hub
    wheel.circle((0, 0), 9.0, 7, 25)
    spokes = 32
    for i in range(spokes):                      # crossed: each leaves the hub at a slant
        at = 2 * math.pi * i / spokes
        lean = math.radians(62 if i % 2 else -62)
        wheel.line((22 * math.cos(at + lean), 22 * math.sin(at + lean)),
                   (296 * math.cos(at), 296 * math.sin(at)), 9, 13)
    wheel.line((0, -296), (0, -262), 7, 50)      # valve
    return wheel


def draw_bicycle(wheel_block):
    bike = DwgSpace(DWG_MODEL_SPACE, model=True)
    rear, front = (0.0, 340.0), (1020.0, 340.0)
    crank, seat = (425.0, 280.0), (285.0, 760.0)
    head_top, head_low = (838.0, 818.0), (884.0, 690.0)
    bike.insert(wheel_block, rear, 0.0)
    bike.insert(wheel_block, front, 11.0)

    red, dark, grey = 1, 7, 8
    bike.tube(crank, seat, 30, red)                            # frame
    bike.tube((292.0, 730.0), (846.0, 792.0), 30, red)
    bike.tube(crank, (878.0, 706.0), 34, red)
    bike.tube(crank, rear, 20, red)
    bike.tube(rear, (292.0, 728.0), 16, red)
    bike.tube(head_top, head_low, 40, red)
    bike.polyline([(870.0, 690.0), (905.0, 590.0, 0.12), (1012.0, 340.0), (1028.0, 340.0, -0.12),
                   (926.0, 592.0), (900.0, 698.0)], colour=red, weight=70)   # fork
    bike.tube(seat, (258.0, 855.0), 22, grey)                  # seat post, saddle
    bike.polyline([(150.0, 878.0, -0.25), (172.0, 906.0, 0.06), (268.0, 892.0, -0.05), (392.0, 890.0, -0.6),
                   (394.0, 874.0, 0.12), (260.0, 856.0, 0.1)], closed=True, colour=dark, weight=80)
    bike.tube(head_top, (820.0, 868.0), 24, grey)              # stem, drop handlebar
    bike.tube((820.0, 868.0), (905.0, 884.0), 24, grey)
    bike.arc((905.0, 812.0), 72.0, 270.0, 90.0, dark, 80)
    bike.arc((905.0, 812.0), 52.0, 270.0, 90.0, dark, 80)
    bike.polyline([(905.0, 760.0), (820.0, 760.0, 1.0), (820.0, 740.0), (905.0, 740.0)], colour=dark, weight=80)
    bike.polyline([(968.0, 846.0), (1000.0, 838.0, -0.2), (992.0, 742.0)], colour=grey, weight=70)   # brake lever

    bike.circle(crank, 96.0, grey, 60)                         # chain wheel, crank, pedals
    bike.circle(crank, 84.0, grey, 18)
    bike.circle(crank, 22.0, dark, 25)
    for i in range(5):
        a = math.radians(90 + 72 * i)
        bike.line((crank[0] + 22 * math.cos(a), crank[1] + 22 * math.sin(a)),
                  (crank[0] + 84 * math.cos(a), crank[1] + 84 * math.sin(a)), grey, 60)
    for i in range(44):                                        # its teeth
        a = 2 * math.pi * i / 44
        bike.line((crank[0] + 96 * math.cos(a), crank[1] + 96 * math.sin(a)),
                  (crank[0] + 102 * math.cos(a), crank[1] + 102 * math.sin(a)), grey, 13)
    for sign in (1, -1):
        end = (crank[0] + sign * 150.0, crank[1] - sign * 78.0)
        bike.tube(crank, end, 18, dark, 60)
        bike.circle(end, 11.0, dark, 25)
        bike.polyline([(end[0] - 48, end[1] - 9), (end[0] + 48, end[1] - 9, 1.0), (end[0] + 48, end[1] + 9),
                       (end[0] - 48, end[1] + 9, 1.0)], closed=True, colour=dark, weight=60)
    bike.circle(rear, 46.0, grey, 25)                          # sprocket and chain
    bike.circle(rear, 36.0, grey, 18)
    for sign in (1, -1):
        bike.line((rear[0] - 6.0 * sign * 0.5, rear[1] + sign * 48.0),
                  (crank[0] + 10.0 * sign, crank[1] + sign * 100.0), dark, 50)
    bike.arc(rear, 366.0, 40.0, 168.0, dark, 80)               # mudguard and its stay
    a = math.radians(150)
    bike.line((rear[0] + 24 * math.cos(a), rear[1] + 24 * math.sin(a)),
              (rear[0] + 366 * math.cos(a), rear[1] + 366 * math.sin(a)), dark, 25)
    bike.line((-420.0, 0.0), (1440.0, 0.0), 8, 70)             # ground
    for i in range(31):
        x = -400.0 + 60.0 * i
        bike.line((x, 0.0), (x - 26.0, -26.0), 8, 13)
    return bike


def write_dwg(path):
    with open(DWG_SKELETON, "rb") as f:
        old = f.read()
    count = struct.unpack_from("<I", old, 0x15)[0]
    sections = [struct.unpack_from("<BII", old, 0x19 + 9 * i) for i in range(count)]

    def modular(p, signed):
        value = shift = 0
        while old[p] & 0x80:
            value |= (old[p] & 0x7F) << shift
            shift += 7
            p += 1
        value |= (old[p] & (0x3F if signed else 0x7F)) << shift
        return (-value if signed and old[p] & 0x40 else value), p + 1

    # The skeleton's object map: handle -> the object's bytes.
    objects = {}
    p = sections[2][1]
    while struct.unpack_from(">H", old, p)[0] > 2:
        end = p + struct.unpack_from(">H", old, p)[0]
        q, handle, offset = p + 2, 0, 0
        while q < end:
            step, q = modular(q, False)
            move, q = modular(q, True)
            handle, offset = handle + step, offset + move
            size = struct.unpack_from("<H", old, offset)[0]
            objects[handle] = (offset, old[offset:offset + size + 4])
        p = end + 2
    start = min(offset for offset, _ in objects.values())
    objects = {h: data for h, (_, data) in objects.items() if h not in DWG_TEST_ENTITIES}

    wheel_header, wheel_block = 0x120, 0x121
    wheel = draw_wheel(wheel_header)
    wheel_last = wheel.write(objects, wheel_block + 1)
    wheel_endblk = wheel_last + 1
    bike = draw_bicycle(wheel_header)
    bike_first = wheel_endblk + 1
    bike_last = bike.write(objects, bike_first)
    objects[wheel_block] = dwg_entity(4, wheel_block, lambda w: w.T("WHEEL"), [], wheel_header)
    objects[wheel_endblk] = dwg_entity(5, wheel_endblk, lambda w: None, [], wheel_header)
    objects[wheel_header] = dwg_block_header(wheel_header, "WHEEL", wheel_block, wheel_endblk, wheel_block + 1,
                                             wheel_last, (bike_first, bike_first + 1))
    objects[DWG_MODEL_SPACE] = dwg_block_header(DWG_MODEL_SPACE, "*Model_Space", DWG_MODEL_BLOCK,
                                                DWG_MODEL_ENDBLK, bike_first, bike_last)
    control = Bits()
    control.BL(0)
    control.BL(1)
    objects[DWG_BLOCK_CONTROL] = dwg_object(48, DWG_BLOCK_CONTROL, control, [
        (4, 0), (3, 0), (2, wheel_header), (3, DWG_MODEL_SPACE), (3, DWG_PAPER_SPACE)])

    out = bytearray(old[:start])
    offsets = {}
    for handle in sorted(objects):
        offsets[handle] = len(out)
        out += objects[handle]

    def pack_modular(value, signed):
        negative, value = value < 0, abs(value)
        data = bytearray()
        while value > (0x3F if signed else 0x7F):
            data.append(value & 0x7F | 0x80)
            value >>= 7
        data.append(value | (0x40 if negative else 0))
        return bytes(data)

    # The object map, in sections of at most 2032 bytes, then an empty one.
    map_start = len(out)
    pages, page, at = [], b"", (0, 0)
    for handle in sorted(offsets):
        pair = pack_modular(handle - at[0], False) + pack_modular(offsets[handle] - at[1], True)
        if len(page) + len(pair) > 2030:
            pages.append(page)
            page, at = b"", (0, 0)
            pair = pack_modular(handle, False) + pack_modular(offsets[handle], True)
        page += pair
        at = (handle, offsets[handle])
    for page in pages + [page, b""]:
        record = struct.pack(">H", len(page) + 2) + page
        out += record + struct.pack(">H", crc16(record))
    placed = {2: (map_start, len(out) - map_start)}
    for i, (_, address, size) in enumerate(sections):
        if i > 2 and size:
            placed[i] = (len(out), size)
            out += old[address:address + size]
    for i, (record, address, size) in enumerate(sections):
        struct.pack_into("<BII", out, 0x19 + 9 * i, record, *placed.get(i, (address, size)))
    end = 0x19 + 9 * count
    struct.pack_into("<H", out, end, crc16(out[:end], 0) ^ {3: 0xA598, 4: 0x8101, 5: 0x3CC4, 6: 0x8461}[count])
    with open(path, "wb") as f:
        f.write(out)
    print(f"{os.path.basename(path)}: {len(out)} bytes, {len(bike.items)} entities, "
          f"{len(wheel.items)} in the WHEEL block")


if __name__ == "__main__":
    write_ai(os.path.join(HERE, "AI", "lighthouse.ai"))
    write_dxf(os.path.join(HERE, "DXF", "cable-stayed-bridge.dxf"))
    write_dwg(os.path.join(HERE, "DWG", "bicycle.dwg"))
