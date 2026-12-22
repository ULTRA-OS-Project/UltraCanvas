#!/usr/bin/env python3
"""Calculates Tests/Spreadsheet/FormulaReference.tsv with LibreOffice.

The file is the list of formulas and their results in one: this script reads
the data sheet and the formulas from it, has LibreOffice calculate them and
writes the results back. SpreadsheetFormulaReferenceTest then holds the
engine to them; the test itself needs only the file.

A line with a note after its result is not touched: there LibreOffice does
something else than Excel, or something of its own, and the result is the one
Excel's rules give (the note says what the difference is); no Excel was run. To add a formula, write a line with
only the formula, run this script, and read what it filled in.

    python3 scripts/make_formula_reference.py            write the results
    python3 scripts/make_formula_reference.py --check    only say what differs
    python3 scripts/make_formula_reference.py --soffice /opt/libreoffice/program/soffice

Lines (tab-separated):
    data <cell> <value>            a cell of the data sheet, or its formula
    =FORMULA <value> [note]        entered as in Excel 365: arrays spill
    old=FORMULA <value> [note]     as in a file of a program without spills
    {RxC}=FORMULA <value> ...      an array result, row by row
A value is n:<number>, t:<text>, b:TRUE, e:#N/A or empty; \\t \\n \\\\ in texts.

Version: 1.0.0
Last Modified: 2026-12-22
Author: UltraCanvas Framework
"""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.etree import ElementTree
from xml.sax.saxutils import escape

FILE = Path(__file__).resolve().parent.parent / "Tests" / "Spreadsheet" / "FormulaReference.tsv"
NS = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
# Functions an .xlsx stores with a prefix (UltraCanvasSpreadsheetExcelFormula.h).
FUTURE = ("XLOOKUP XMATCH SORTBY UNIQUE SEQUENCE RANDARRAY LET TEXTJOIN CONCAT IFS SWITCH MAXIFS MINIFS XOR IFNA "
          "DAYS STDEV.S STDEV.P VAR.S VAR.P MODE.SNGL RANK.EQ CEILING.MATH FLOOR.MATH").split()
PLAIN, ARRAY, BLOCK = 52, 54, 60   # the columns AZ, BB and BH of the formulas, right of all data

HEAD = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
OFFICE = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PARTS = {
    "[Content_Types].xml": HEAD + '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="xml" ContentType="application/xml"/>'
        '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
        '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
        "</Types>",
    "_rels/.rels": HEAD + '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        f'<Relationship Id="rId1" Type="{OFFICE}/officeDocument" Target="xl/workbook.xml"/></Relationships>',
    "xl/workbook.xml": HEAD + f'<workbook xmlns="{NS[1:-1]}" xmlns:r="{OFFICE}">'
        '<sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>',
    "xl/_rels/workbook.xml.rels": HEAD + '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        f'<Relationship Id="rId1" Type="{OFFICE}/worksheet" Target="worksheets/sheet1.xml"/></Relationships>',
}


def letters(col):
    out = ""
    while col:
        col, rest = divmod(col - 1, 26)
        out = chr(65 + rest) + out
    return out


def unescape(text):
    return re.sub(r"\\(.)", lambda m: {"t": "\t", "n": "\n"}.get(m.group(1), m.group(1)), text)


def escaped(text):
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")


def excel_text(formula):
    """The formula as an .xlsx stores it, without its '='."""
    parts = re.split(r'("(?:[^"]|"")*")', formula[1:])
    for i in range(0, len(parts), 2):
        p = re.sub(r"(?<![\w.])(" + "|".join(map(re.escape, FUTURE)) + r")\(", r"_xlfn.\1(", parts[i])
        p = re.sub(r"(?<![\w.])(FILTER|SORT)\(", r"_xlfn._xlws.\1(", p)
        parts[i] = re.sub(r"\b(xx|yy)\b", r"_xlpm.\1", p)   # the names LET defines here
    return "".join(parts)


def constant(value):
    kind, body = value[:2], unescape(value[2:])
    if kind == "n:":
        return "", f"<v>{body}</v>"
    if kind == "b:":
        return ' t="b"', f"<v>{int(body == 'TRUE')}</v>"
    if kind == "t:":
        return ' t="inlineStr"', f'<is><t xml:space="preserve">{escape(body)}</t></is>'
    return "", f"<f>{escape(excel_text(unescape(value)))}</f>"


def calculate(lines, soffice):
    """{cell: value} as LibreOffice calculates the sheet, and where each line's results are."""
    cells, places, block_row = {}, {}, 1
    for i, line in enumerate(lines):
        fields = line.split("\t")
        if fields[0] == "data":
            col, row = re.match(r"([A-Z]+)(\d+)$", fields[1]).groups()
            cells[(int(row), sum((ord(c) - 64) * 26 ** k for k, c in enumerate(reversed(col))))] = constant(fields[2])
            continue
        if not line or line[0] == "#":
            continue
        array = re.match(r"\{(\d+)x(\d+)\}(.*)", fields[0], re.S)
        if array:
            rows, cols = int(array[1]), int(array[2])
            ref = f"{letters(BLOCK)}{block_row}:{letters(BLOCK + cols - 1)}{block_row + rows - 1}"
            cells[(block_row, BLOCK)] = ("", f'<f t="array" ref="{ref}">{escape(excel_text(unescape(array[3])))}</f>')
            places[i] = [f"{letters(BLOCK + c)}{block_row + r}" for r in range(rows) for c in range(cols)]
            block_row += rows + 1
            continue
        formula = escape(excel_text(unescape(fields[0][3:] if fields[0].startswith("old=") else fields[0])))
        cells[(i + 1, PLAIN)] = ("", f"<f>{formula}</f>")
        cells[(i + 1, ARRAY)] = ("", f'<f t="array" ref="{letters(ARRAY)}{i + 1}">{formula}</f>')
        places[i] = [f"{letters(PLAIN)}{i + 1}", f"{letters(ARRAY)}{i + 1}"]

    rows = {}
    for (row, col), (kind, body) in sorted(cells.items()):
        rows.setdefault(row, []).append(f'<c r="{letters(col)}{row}"{kind}>{body}</c>')
    sheet = HEAD + f'<worksheet xmlns="{NS[1:-1]}"><sheetData>' + "".join(
        f'<row r="{r}">{"".join(c)}</row>' for r, c in rows.items()) + "</sheetData></worksheet>"

    with tempfile.TemporaryDirectory() as folder:
        source, out = Path(folder) / "reference.xlsx", Path(folder) / "out"
        with zipfile.ZipFile(source, "w", zipfile.ZIP_DEFLATED) as z:
            for name, text in {**PARTS, "xl/worksheets/sheet1.xml": sheet}.items():
                z.writestr(name, text)
        command = [soffice, f"-env:UserInstallation={(Path(folder) / 'profile').as_uri()}", "--headless",
                   "--convert-to", "xlsx:Calc MS Excel 2007 XML", "--outdir", str(out), str(source)]
        for _ in range(2):   # the first start of a new profile may end early
            subprocess.run(command, check=False, capture_output=True, timeout=300)
            if (out / "reference.xlsx").exists():
                break
        with zipfile.ZipFile(out / "reference.xlsx") as z:
            shared = ["".join(t.text or "" for t in si.iter(NS + "t"))
                      for si in ElementTree.fromstring(z.read("xl/sharedStrings.xml")).iter(NS + "si")]
            root = ElementTree.fromstring(z.read("xl/worksheets/sheet1.xml"))
    results = {}
    for c in root.iter(NS + "c"):
        v, kind = c.find(NS + "v"), c.get("t", "n")
        text = v.text if v is not None else None
        if text is None:
            results[c.get("r")] = "t:" if kind == "str" else ""
        elif kind == "s":
            results[c.get("r")] = "t:" + escaped(shared[int(text)])
        elif kind == "b":
            results[c.get("r")] = "b:TRUE" if text == "1" else "b:FALSE"
        else:
            results[c.get("r")] = {"n": "n:", "e": "e:"}.get(kind, "t:") + escaped(text)
    return results, places


def same(a, b):
    if a == b:
        return True
    if a[:2] == b[:2] == "n:":
        x, y = float(a[2:]), float(b[2:])
        return abs(x - y) <= 1e-12 * max(1, abs(x), abs(y))
    return False


def result_of(line, results, cells):
    values = [results.get(at, "") for at in cells]
    if line[0] == "{":
        return values
    plain, array = values
    # Excel 365 calculates every formula as an array formula, so that is the
    # result - but LibreOffice writes TRUE as 1 there.
    if line.startswith("old=") or plain[:2] == "b:":
        return [plain]
    return [array]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true", help="write nothing, only list what differs")
    parser.add_argument("--soffice", default=shutil.which("soffice") or shutil.which("libreoffice"))
    parser.add_argument("file", nargs="?", type=Path, default=FILE)
    args = parser.parse_args()
    if not args.soffice:
        sys.exit("LibreOffice not found: name it with --soffice")
    lines = args.file.read_text(encoding="utf-8").split("\n")
    results, places = calculate(lines, args.soffice)
    changed = kept = 0
    for i, cells in places.items():
        fields = lines[i].split("\t")
        count = len(cells) if lines[i][0] == "{" else 1
        if len(fields) > 1 + count:
            kept += 1
            continue
        wanted = result_of(lines[i], results, cells)
        had = fields[1:]
        if len(had) == len(wanted) and all(map(same, had, wanted)):
            continue
        changed += 1
        print(f"{fields[0]}\n    was {' '.join(had) or 'without a result'}\n    is  {' '.join(wanted)}")
        lines[i] = "\t".join([fields[0], *wanted])
    print(f"{len(places)} formulas, {changed} changed, {kept} kept with their note")
    if changed and not args.check:
        args.file.write_text("\n".join(lines), encoding="utf-8")
    return 1 if changed and args.check else 0


if __name__ == "__main__":
    sys.exit(main())
