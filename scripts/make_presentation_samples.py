#!/usr/bin/env python3
"""Rebuilds the demo's sample presentation, media/docs/presentation.pptx /
.ppt / .odp: one deck in the three formats the demo's Presentations page
opens (and FileLoaderOfficeKindTest reads).

    python3 scripts/make_presentation_samples.py             # all three
    python3 scripts/make_presentation_samples.py --ppt-only  # the .ppt from the checked-in .pptx

The deck - six 16:9 slides: a title, bullets, a table, a chart, a picture
(media/docs/Logo_Texter.png) and four shapes, with notes and transitions - is
built by python-pptx (pip install python-pptx pillow lxml); LibreOffice
(soffice on the PATH) writes the .odp and the .ppt from it, so each format is
written by a producer independent of UltraCanvas.

The .ppt goes by way of an .odp whose four shapes are LibreOffice's own
(round-rectangle, ellipse, right-arrow, hexagon) instead of the DrawingML
presets it imported from the .pptx: those it writes into a .ppt as outlines of
their own whose formulas lose DrawingML's 100000 to 32767, which no reader -
LibreOffice included - can draw back (UltraCanvasPresentationPpt.md, "Shapes
LibreOffice wrote"). Its own shapes it writes with their binary shape types.
The .ppt is then written again without the 400 KB thumbnail LibreOffice puts
in it (Tests/fixtures/make-ppt-fixtures.py's strip_thumbnail; pip install
olefile). A rebuilt file differs in its timestamps, not in what it shows.
"""
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "media", "docs")

# DrawingML preset -> LibreOffice's own shape and its modifiers (in its 21600
# space), matched to the preset's defaults in the deck's 2.4" x 2" boxes.
NATIVE_SHAPES = {
    "ooxml-roundRect": ("round-rectangle", "3600"),
    "ooxml-ellipse": ("ellipse", None),
    "ooxml-rightArrow": ("right-arrow", "12600 5400"),
    "ooxml-hexagon": ("hexagon", "4500"),
}


def build_deck(logo, out):
    from pptx import Presentation
    from pptx.util import Inches, Pt, Emu
    from pptx.dml.color import RGBColor
    from pptx.chart.data import CategoryChartData
    from pptx.enum.chart import XL_CHART_TYPE, XL_LEGEND_POSITION
    from pptx.enum.shapes import MSO_SHAPE
    from pptx.enum.text import PP_ALIGN
    from lxml import etree

    prs = Presentation()
    prs.slide_width, prs.slide_height = Inches(13.333), Inches(7.5)   # 16:9
    P = '{http://schemas.openxmlformats.org/presentationml/2006/main}'

    def transition(slide, kind, attrs=None, speed='med'):
        # <p:transition> goes after <p:clrMapOvr> (or <p:cSld>) and before <p:timing>.
        t = etree.SubElement(slide._element, P + 'transition', spd=speed)
        etree.SubElement(t, P + kind, **(attrs or {}))
        timing = slide._element.find(P + 'timing')
        if timing is not None: timing.addprevious(t)

    def notes(slide, text):
        slide.notes_slide.notes_text_frame.text = text

    accent = RGBColor(0x1F, 0x5F, 0xAD)

    # 1. Title
    s = prs.slides.add_slide(prs.slide_layouts[0])
    s.shapes.title.text = "UltraCanvas Presentations"
    s.placeholders[1].text = "One deck in three formats: .pptx, .ppt and .odp"
    notes(s, "This sample ships with the UltraCanvas demo. The same deck is saved as PowerPoint (.pptx), "
             "PowerPoint 97-2003 (.ppt) and OpenDocument (.odp); each is read by its own reader.")

    # 2. Bullets
    s = prs.slides.add_slide(prs.slide_layouts[1])
    s.shapes.title.text = "What the page shows"
    tf = s.placeholders[1].text_frame
    items = [("Open a deck: .pptx, .ppt or .odp", 0),
             ("Every slide drawn by the same painter as thumbnails, the show and PDF", 1),
             ("Edit it: move, resize and turn shapes, reorder slides, undo and redo", 0),
             ("Play it as a slide show, with transitions and timings", 0),
             ("Save it as .pptx or .odp", 0)]
    tf.text = items[0][0]
    for text, level in items[1:]:
        p = tf.add_paragraph(); p.text = text; p.level = level
    transition(s, 'fade')
    notes(s, "Click a slide in the strip to show it; drag it to move it.")

    # 3. Table
    s = prs.slides.add_slide(prs.slide_layouts[5])
    s.shapes.title.text = "Formats"
    rows = [("Format", "Extensions", "Read", "Written"),
            ("PowerPoint", ".pptx .ppsx .potx", "yes", "yes"),
            ("PowerPoint 97-2003", ".ppt .pps .pot", "yes", "no"),
            ("OpenDocument", ".odp .otp .fodp", "yes", "yes")]
    tbl = s.shapes.add_table(len(rows), 4, Inches(1.2), Inches(2.0), Inches(10.9), Inches(2.8)).table
    for r, row in enumerate(rows):
        for c, value in enumerate(row):
            cell = tbl.cell(r, c); cell.text = value
            for p in cell.text_frame.paragraphs:
                p.font.size = Pt(22)
                if c >= 2: p.alignment = PP_ALIGN.CENTER
    transition(s, 'push', {'dir': 'u'})

    # 4. Chart
    s = prs.slides.add_slide(prs.slide_layouts[5])
    s.shapes.title.text = "A chart from the deck's own data"
    data = CategoryChartData()
    data.categories = ["Q1", "Q2", "Q3", "Q4"]
    data.add_series("North", (12, 15, 18, 22))
    data.add_series("South", (9, 11, 16, 19))
    chart = s.shapes.add_chart(XL_CHART_TYPE.COLUMN_CLUSTERED, Inches(1.5), Inches(1.8),
                               Inches(10.3), Inches(5.0), data).chart
    chart.has_legend = True
    chart.legend.position = XL_LEGEND_POSITION.BOTTOM
    chart.legend.include_in_layout = False
    transition(s, 'wipe', {'dir': 'r'})
    notes(s, "The chart's numbers are kept in the deck, so it is drawn from them, not from a picture.")

    # 5. Picture
    s = prs.slides.add_slide(prs.slide_layouts[5])
    s.shapes.title.text = "Pictures"
    pic = s.shapes.add_picture(logo, Inches(4.9), Inches(2.0), height=Inches(3.5))
    box = s.shapes.add_textbox(Inches(1.0), Inches(6.0), Inches(11.3), Inches(0.8))
    box.text_frame.text = "A picture keeps its bytes in the deck and is saved with it."
    box.text_frame.paragraphs[0].alignment = PP_ALIGN.CENTER
    box.text_frame.paragraphs[0].font.size = Pt(20)
    transition(s, 'fade')

    # 6. Shapes
    s = prs.slides.add_slide(prs.slide_layouts[5])
    s.shapes.title.text = "Shapes and colours"
    specs = [(MSO_SHAPE.ROUNDED_RECTANGLE, 1.0, "Rounded", RGBColor(0x1F, 0x5F, 0xAD)),
             (MSO_SHAPE.OVAL, 4.2, "Oval", RGBColor(0x2E, 0x8B, 0x57)),
             (MSO_SHAPE.RIGHT_ARROW, 7.4, "Arrow", RGBColor(0xE0, 0x8A, 0x1E)),
             (MSO_SHAPE.HEXAGON, 10.3, "Hexagon", RGBColor(0x8E, 0x44, 0xAD))]
    for kind, x, label, color in specs:
        shape = s.shapes.add_shape(kind, Inches(x), Inches(2.6), Inches(2.4), Inches(2.0))
        shape.fill.solid(); shape.fill.fore_color.rgb = color
        shape.line.color.rgb = RGBColor(0x33, 0x33, 0x33)
        shape.text_frame.text = label
        shape.text_frame.paragraphs[0].font.size = Pt(22)
        shape.text_frame.paragraphs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
    transition(s, 'push', {'dir': 'l'})
    notes(s, "Select a shape to move, resize or turn it; Ctrl+Z undoes.")

    prs.core_properties.title = "UltraCanvas Presentations"
    prs.core_properties.author = "UltraCanvas"
    prs.save(out)


def convert(soffice, profile, source, kind, outdir):
    subprocess.run([soffice, "-env:UserInstallation=" + profile, "--headless", "--convert-to", kind,
                    "--outdir", outdir, source], check=True, stdout=subprocess.DEVNULL)
    made = os.path.join(outdir, os.path.splitext(os.path.basename(source))[0] + "." + kind)
    if not os.path.exists(made):
        raise SystemExit("LibreOffice wrote no ." + kind + " for " + source)
    return made


def native_shapes(odp_in, odp_out):
    """The .odp with its DrawingML presets as LibreOffice's own shapes."""
    def replace(match):
        whole = match.group(0)
        kind = re.search(r'draw:type="([^"]+)"', whole).group(1)
        if kind not in NATIVE_SHAPES:
            return whole
        name, modifiers = NATIVE_SHAPES[kind]
        mirror = " ".join(re.findall(r'draw:mirror-(?:horizontal|vertical)="[^"]*"', whole))
        out = '<draw:enhanced-geometry %s svg:viewBox="0 0 21600 21600" draw:type="%s"' % (mirror, name)
        if modifiers:
            out += ' draw:modifiers="%s"' % modifiers
        return out + "/>"

    with zipfile.ZipFile(odp_in) as source, zipfile.ZipFile(odp_out, "w") as target:
        # mimetype first and stored, as ODF asks.
        names = sorted(source.namelist(), key=lambda n: n != "mimetype")
        for name in names:
            data = source.read(name)
            if name == "content.xml":
                text = re.sub(r"<draw:enhanced-geometry\b[^>]*?(?:/>|>.*?</draw:enhanced-geometry>)", replace,
                              data.decode("utf-8"), flags=re.S)
                data = text.encode("utf-8")
            target.writestr(name, data, zipfile.ZIP_STORED if name == "mimetype" else zipfile.ZIP_DEFLATED)


def main() -> int:
    ppt_only = "--ppt-only" in sys.argv[1:]
    soffice = shutil.which("soffice") or shutil.which("libreoffice")
    if not soffice:
        print("soffice (LibreOffice) is not on the PATH", file=sys.stderr)
        return 1
    spec = importlib.util.spec_from_file_location(
        "make_ppt_fixtures", os.path.join(ROOT, "Tests", "fixtures", "make-ppt-fixtures.py"))
    fixtures = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fixtures)
    with tempfile.TemporaryDirectory() as work:
        profile = "file://" + os.path.join(work, "profile")
        pptx = os.path.join(work, "presentation.pptx")
        if ppt_only:
            shutil.copyfile(os.path.join(DOCS, "presentation.pptx"), pptx)
        else:
            build_deck(os.path.join(DOCS, "Logo_Texter.png"), pptx)
            shutil.copyfile(pptx, os.path.join(DOCS, "presentation.pptx"))
            print("wrote presentation.pptx")
        odp = convert(soffice, profile, pptx, "odp", work)
        if not ppt_only:
            shutil.copyfile(odp, os.path.join(DOCS, "presentation.odp"))
            print("wrote presentation.odp")
        native_dir = os.path.join(work, "native")
        os.makedirs(native_dir)
        native = os.path.join(native_dir, "presentation.odp")
        native_shapes(odp, native)
        ppt = convert(soffice, profile, native, "ppt", native_dir)
        fixtures.strip_thumbnail(ppt, os.path.join(DOCS, "presentation.ppt"))
        print("wrote presentation.ppt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
