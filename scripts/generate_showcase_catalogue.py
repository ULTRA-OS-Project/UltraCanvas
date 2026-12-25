#!/usr/bin/env python3
"""Writes Docs/UltraCanvasShowcaseCatalogue.md from the DemoApp's component tree.

The showcase catalogue lists every page of seven of the DemoApp's categories -
basic and complex UI elements, charts, diagrams, infographics, widgets and
tools - by name, with the description and the variants the page shows, and
counts them. It was written by hand from Apps/DemoApp/UltraCanvasDemo.cpp on
2026-12-23 (#1635), and a hand-made list of a tree that keeps growing is out of
date by the next page added. So the page is generated: this reads the
DemoCategoryBuilder calls (`chartBuilder.AddItem("id", Tr("Name"),
Tr("Description"), ...).AddVariant("id", Tr("Variant"))`) and writes the
document; CI runs it with --check, which fails when the document is not what
the source gives. Adding a page to the demo therefore means running this once.

What it reads:
- An AddItem of one of the seven builders, its name and description (one
  string literal or several in a row, as C++ joins them) and its AddVariant
  calls; a variant equal to the page's name is left out.
- Lines commented out with // are left out, as are /* ... */ blocks.
- A page registered twice in #ifdef / #else (OCR, Vectorizer: one page for a
  build with the plugin, one without) is listed once.
- A page inside an `#ifndef __EMSCRIPTEN__` block is marked as not in the
  browser build.
- The first two chart pages whose name starts with "Chart Engine" are not
  chart types; the counts say so.

Usage:
    python3 scripts/generate_showcase_catalogue.py           # rewrite the doc
    python3 scripts/generate_showcase_catalogue.py --check   # CI: fail if stale

Version: 1.0.0
Last Modified: 2026-12-25
Author: UltraCanvas Framework / ULTRA OS
"""
import argparse
import html
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Apps" / "DemoApp" / "UltraCanvasDemo.cpp"
DOC = ROOT / "Docs" / "UltraCanvasShowcaseCatalogue.md"

# (builder variable, heading, sentence under the heading)
CATEGORIES = [
    ("basicBuilder", "Basic UI elements",
     "The everyday controls every application is built from."),
    ("extendedBuilder", "Complex UI elements",
     "Larger elements with an engine of their own."),
    ("chartBuilder", "Charts",
     "Data charts. The *Chart Engine* pages are not chart types: one shows how "
     "to write a new chart type on the shared engine, the other compares it "
     "with the charts it replaces."),
    ("diagramBuilder", "Diagrams", "Diagrams for structure, flow and relations."),
    ("infoBuilder", "Infographics", "Diagrams made for presenting."),
    ("widgetsBuilder", "Widgets", "Ready-made assemblies of elements for a whole task."),
    ("toolsBuilder", "Tools", "Codes, recognition and rendering tools."),
]

LITERAL = r'"((?:[^"\\]|\\.)*)"'
# One string argument: Tr("...") or a bare "..."; several adjacent literals
# (C++ joins them) inside the Tr( ) or bare.
ARGUMENT = r'(?:Tr\(\s*)?((?:"(?:[^"\\]|\\.)*"\s*)+)\)?'
ADD_ITEM = re.compile(r'(\w+)\s*\.AddItem\(\s*"[^"]*"\s*,\s*' + ARGUMENT + r'\s*,\s*' + ARGUMENT, re.S)
ADD_VARIANT = re.compile(r'\.AddVariant\(\s*"[^"]*"\s*,\s*' + ARGUMENT, re.S)
# Where one registration statement ends: the next builder call, a builder's
# declaration, or a preprocessor line.
BOUNDARY = re.compile(r'\w+Builder\s*\.AddItem\(|auto \w+Builder\s*=|^[ \t]*#', re.M)


def strip_comments(text):
    """The source without /* */ blocks and // lines, line count kept, so a
    commented-out page is not read. String literals holding // are kept: only
    a line whose first non-blank characters are // is dropped, and the tail
    of a line after a // that is not inside a string."""
    text = re.sub(r'/\*.*?\*/', lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    out = []
    for line in text.split("\n"):
        if line.lstrip().startswith("//"):
            out.append("")
            continue
        in_string = False
        cut = len(line)
        i = 0
        while i < len(line):
            c = line[i]
            if c == "\\" and in_string:
                i += 2
                continue
            if c == '"':
                in_string = not in_string
            elif not in_string and line.startswith("//", i):
                cut = i
                break
            i += 1
        out.append(line[:cut])
    return "\n".join(out)


def literal_text(argument):
    """The text of one argument: its literals joined, escapes and entities
    resolved."""
    parts = re.findall(LITERAL, argument)
    text = "".join(parts).replace('\\"', '"').replace("\\n", " ").replace("\\\\", "\\")
    return html.unescape(text).strip()


def browser_excluded_spans(text):
    """(start, end) offsets of the `#ifndef __EMSCRIPTEN__` branches: what the
    browser build leaves out. The #else of such a block is the browser's."""
    spans = []
    stack = []  # (kind, start) - kind True for an #ifndef __EMSCRIPTEN__ branch
    for m in re.finditer(r'^[ \t]*#[ \t]*(if\w*|else|elif|endif)\b(.*)$', text, re.M):
        word, rest = m.group(1), m.group(2).strip()
        if word.startswith("if"):
            excluded = word == "ifndef" and rest.startswith("__EMSCRIPTEN__")
            stack.append([excluded, m.end()])
        elif word in ("else", "elif") and stack:
            kind, start = stack[-1]
            if kind:
                spans.append((start, m.start()))
            stack[-1] = [False, m.end()]
        elif word == "endif" and stack:
            kind, start = stack.pop()
            if kind:
                spans.append((start, m.start()))
    return spans


def parse(source_text):
    """{builder variable: [(name, description, [variants], browser_excluded)]}
    in the order the source registers them, each name once."""
    text = strip_comments(source_text)
    excluded = browser_excluded_spans(text)
    bounds = [m.start() for m in BOUNDARY.finditer(text)] + [len(text)]
    wanted = {var for var, _, _ in CATEGORIES}
    pages = {var: [] for var in wanted}
    seen = {var: set() for var in wanted}
    for m in ADD_ITEM.finditer(text):
        var = m.group(1)
        if var not in wanted:
            continue
        name = literal_text(m.group(2))
        if name in seen[var]:
            continue
        seen[var].add(name)
        end = next(b for b in bounds if b > m.start())
        segment = text[m.start():end]
        description = literal_text(m.group(3))
        variants = [literal_text(v) for v in ADD_VARIANT.findall(segment)]
        variants = [v for v in variants if v and v != name]
        in_excluded = any(start <= m.start() < stop for start, stop in excluded)
        pages[var].append((name, description, variants, in_excluded))
    return pages


def entry(number, page):
    name, description, variants, browser_excluded = page
    line = f"{number}. **{name}**"
    description = description.rstrip(".,").rstrip()
    if description and description.lower() != name.lower():
        line += ": " + description
    if browser_excluded:
        line += " (not in the browser build)"
    if variants:
        line += ". Variants: " + ", ".join(variants)
    if not line.endswith(("**", ".")):
        line += "."
    return line


def anchor(heading):
    return heading.lower().replace(" ", "-")


def render(pages):
    counts = [(title, len(pages[var])) for var, title, _ in CATEGORIES]
    by_title = dict(counts)
    engine_pages = sum(1 for p in pages["chartBuilder"] if p[0].startswith("Chart Engine"))
    chart_types = by_title["Charts"] - engine_pages
    diagram_types = by_title["Diagrams"] + by_title["Infographics"]
    total = sum(c for _, c in counts)

    out = [
        "# UltraCanvas showcase catalogue - every element, chart and diagram by name",
        "",
        "Every element, chart, diagram, infographic, widget and tool the DemoApp",
        "shows, by its name, with the variants its page demonstrates. Use it to see",
        "at a glance what UltraCanvas can draw. To find the class and header for one",
        "of them, look it up in the element catalogue,",
        "[`UltraCanvas/UltraCanvasUIElements.md`](UltraCanvas/UltraCanvasUIElements.md),",
        "which is the authoritative list for programming.",
        "",
        "One entry per page of the DemoApp's component tree",
        "(`Apps/DemoApp/UltraCanvasDemo.cpp`), with its description and then the",
        "variants the page shows. Pages commented out there are left out; a page",
        "registered twice, for a build with a plugin and one without, is listed",
        "once.",
        "",
        "**Generated** by `scripts/generate_showcase_catalogue.py` from the DemoApp's",
        "source - do not edit it by hand. After adding, renaming or removing a demo",
        "page, run the script and commit this file; CI runs it with `--check`.",
        "",
        "## Contents",
        "",
        "- [Counts](#counts)",
    ]
    out += [f"- [{title}](#{anchor(title)})" for _, title, _ in CATEGORIES]
    out += ["", "## Counts", "", "| Category | Pages |", "|---|---|"]
    for title, count in counts:
        extra = ""
        if title == "Charts" and engine_pages:
            extra = f" ({chart_types} chart types and the {engine_pages} chart-engine pages)"
        out.append(f"| {title} | {count}{extra} |")
    out += [
        f"| **Total** | **{total}** |",
        "",
        f"Diagrams and infographics together are {diagram_types} diagram types.",
        "Many pages show several variants, so the number of distinct looks is far",
        "higher than the number of pages.",
    ]
    for var, title, intro in CATEGORIES:
        out += ["", f"## {title}", "", intro, ""]
        out += [entry(i, page) for i, page in enumerate(pages[var], 1)]
    return "\n".join(out) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true",
                        help="fail when the document is not what the source gives")
    args = parser.parse_args(argv)

    wanted = render(parse(SOURCE.read_text(encoding="utf-8")))
    current = DOC.read_text(encoding="utf-8") if DOC.exists() else ""
    if args.check:
        if current != wanted:
            print(f"{DOC.relative_to(ROOT)} is not what {SOURCE.relative_to(ROOT)} gives: "
                  "a demo page was added, renamed or removed. Run "
                  "python3 scripts/generate_showcase_catalogue.py and commit the result.",
                  file=sys.stderr)
            return 1
        print(f"{DOC.relative_to(ROOT)} is current.")
        return 0
    if current != wanted:
        DOC.write_text(wanted, encoding="utf-8")
        print(f"{DOC.relative_to(ROOT)} written.")
    else:
        print(f"{DOC.relative_to(ROOT)} already current.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
