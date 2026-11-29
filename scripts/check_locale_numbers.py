#!/usr/bin/env python3
"""Flag numbers read from, or written to, a file format through LC_NUMERIC.

`std::stof`, `atof`, `std::to_string(double)` and `snprintf("%g")` all go
through the C locale's decimal point. Every comma-decimal desktop — de_DE,
fr_FR, ru_RU, pt_BR and the rest — stops dead at a '.' when reading and emits
a ',' when writing, and the Linux backend calls `setlocale(LC_ALL, "")` for
XIM, so this is the default state of the framework on half of Europe.

It is not a crash. It is a *different file*:

    opacity="0.25"   read as 0      -> the shape renders invisible
    stroke-width="1.5" read as 1    -> a different drawing
    M 1.5 2          written as `M 1,5 2`  -> reads back as the point (1, 5)
    rgba(…, 0.5)     written as `rgba(…, 0,500000)` -> a 5-argument function
    GDK_SCALE=1.5    read as 1      -> the HiDPI override does nothing

which is why it survived three separate fixes (CSS, SVG, and the 0.9.42
sweep) and kept turning up somewhere else.

The rule, from AGENTS.md: numbers in file formats and wire protocols are
dot-decimal, always. Use `ParseFloatClassic` / `TryParseFloat` to read them
and `FormatFloatClassic` to write them (`UltraCanvasTextUtils.h`).

**Text a person typed or reads is the opposite case** and this check must not
push anyone to "fix" it: a German user types `1,5` into a spinner and expects
`12,5 %` on a chart label. Those sites say so where they are, with a
`// locale-ok: <why>` comment, and never reach the baseline.

`scripts/locale_numbers_baseline.txt` is the other thing: format and protocol
sites that really are wrong and are not fixed yet, recorded so CI can block
new ones while these are worked off. It should trend to empty.

What is reported:

  locale-parse
      std::stof / std::stod / atof / strtod anywhere in the scanned roots.
      Reading is always suspect: even user input is better read with
      TryParseFloat plus an explicit locale step, because stof also throws.

  locale-write
      In a file that writes a format — Storage / Writer / Export / FileIO /
      Serializer, anything under DataFormats/ or Plugins/Vector/, or a file
      that defines a serializer (`X::ToHTML(`, `ToMarkdown`, `ToJSON`, `ToSVG`,
      `ToXML`, `ToCSS`) — a std::to_string of a float, a printf-family
      %f/%g/%e, or an ostringstream that is never imbued with
      std::locale::classic(). The unimbued stream is the one that hid
      SerializePathData's `M 1,5 2` for three releases.

      "A float" is a decimal literal, an `f` suffix or a float/double cast in
      the argument - or a name the file itself, or a repository header it
      includes directly, declares `float` or `double`, so a member such as
      `run.fontSizePt` counts. `UCRichDocument::ToHTML` wrote
      `font-size:24,000000pt` that way, unseen, because the run's field is
      declared a header away. An argument cast to an integer
      (`static_cast<int>(...)`, `std::lround(...)`) is not a float.

      The stream rule only looks at files that mention std::locale::classic
      NOWHERE. A writer that has the idiom is trusted with it: the SVG
      converter streams every number through its own imbued `Num()`, so its
      streams are correct and flagging them would point at the reference
      implementation of the fix. This check is for code that has never heard
      of the problem, which is what VectorStorage was before 0.9.42.

  locale-write (the person's formats)
      In the same writer files, a call of UltraLocalisation's formatting for
      people - FormatNumber, FormatInteger, FormatPercent, FormatFileSize,
      FormatDate, FormatTime, FormatDateTime, FormatDatePattern,
      DecimalSeparator, GroupSeparator. Those are what text a person reads is
      written with (they follow the regional settings: "1,5", "28.11.2026"),
      so they never need `locale-ok` anywhere else - and never belong in a
      file format, where they would write exactly the comma this check exists
      to keep out. UltraLocalisation::ParseNumber, which reads what a person
      typed, is not a locale-parse either.

A site that is deliberately locale-aware says so and is skipped:

    std::stod(text);   // locale-ok: the user typed this into the cell

Usage:
    python3 scripts/check_locale_numbers.py [--strict] [paths...]
    python3 scripts/check_locale_numbers.py --update-baseline

Exits 0 when clean. Without --strict, findings are reported and the exit code
stays 0, so the check can be introduced without blocking unrelated work.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

SEARCH_ROOTS = [
    "UltraCanvas/core",
    "UltraCanvas/include",
    "UltraCanvas/Plugins",
    "UltraCanvas/OS",
    "UltraCanvas/libspecific",
    "SmartHome",
    "UltraAI",
    "UltraCloud",
    "VirtualFS",
    "Apps",
]
SKIP_PARTS = {"third_party", "3rdparty", "build", "cmake-build-debug"}
# Vendored single-file libraries that live outside third_party/.
SKIP_NAMES = {"miniaudio.h", "qoi.h", "qoi.cpp"}
SKIP_DIR_FRAGMENTS = ("/libspecific/FFT/",)
SOURCE_SUFFIXES = {".cpp", ".h", ".hpp", ".mm"}

EXEMPT_RE = re.compile(r"//.*\blocale-ok\b\s*:?\s*(?P<reason>.*)")

# --- reading ---------------------------------------------------------------
PARSE_RE = re.compile(
    r"(?<![\w:.>])(?:std::)?(?P<fn>stof|stod|strtod|strtof|atof)\s*\("
)

# --- writing, in files that write a format ---------------------------------
WRITER_NAME_RE = re.compile(r"(Storage|Writer|Export|FileIO|Serializ|Converter)",
                            re.IGNORECASE)
WRITER_DIR_RE = re.compile(r"/(DataFormats|Vector)/")
# A file that defines a serializer writes a format, whatever it is called.
SERIALIZER_DEF_RE = re.compile(
    r"\b\w+::(?:To|Write)(?:HTML|Html|Markdown|JSON|Json|SVG|Svg|XML|Xml|CSS|Css)\w*\s*\(")

# UltraLocalisation's formatting for people (proposal §6).
PERSON_FORMAT_RE = re.compile(
    r"\bUltraLocalisation::(?P<fn>FormatNumber|FormatInteger|FormatPercent|FormatFileSize|"
    r"FormatDate|FormatTime|FormatDateTime|FormatDatePattern|DecimalSeparator|GroupSeparator)\s*\(")
PRINTF_FLOAT_RE = re.compile(
    r"\b(?:sn|s)?printf\s*\([^;]*?%[-+ #0-9.*]*[fgeFGE]\b")
# to_string of something that is syntactically a float: a decimal literal, an
# `f` suffix, or an explicit float/double cast in the argument.
TO_STRING_FLOAT_RE = re.compile(
    r"\bto_string\s*\((?P<arg>[^();]*(?:\([^()]*\)[^();]*)*)\)")
FLOATISH_RE = re.compile(r"\d*\.\d|\b\d+\.?\d*f\b|\b(?:float|double)\b")
# An argument that is cast to an integer first is an integer, whatever floats
# go into it.
INT_CAST_RE = re.compile(
    r"^\s*(?:static_cast\s*<\s*(?:int|long|long\s+long|unsigned|size_t|u?int\d+_t)\s*>"
    r"|\(\s*(?:int|long|unsigned|size_t)\s*\)|(?:std::)?l?l?round\b)")
# Declarations of names as float / double, and as anything integral - a name
# declared both ways (in two structs) is not known to be a float. A
# declaration may name several (`uint8_t r, g, b, a;`, `float x = 0, y = 0;`).
FLOAT_DECL_RE = re.compile(r"\b(?:float|double)\s+([A-Za-z_][^;(){}]*);")
OTHER_DECL_RE = re.compile(
    r"\b(?:int|long|short|unsigned|size_t|bool|char|u?int\d+_t|std::string)\s+([A-Za-z_][^;(){}]*);")
DECLARATOR_RE = re.compile(r"^\s*\**\s*([A-Za-z_]\w*)")
# The last name of an argument: `run.fontSizePt`, `p->x`, `scale`.
LAST_NAME_RE = re.compile(r"(\w+)\s*$")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
INCLUDE_ROOTS = ["UltraCanvas/include", "UltraCanvas/core", "UltraCanvas/Plugins",
                 "UltraCloud/include", "UltraAI/include", "VirtualFS/include", "SmartHome/include"]
STREAM_DECL_RE = re.compile(r"\b(?:std::)?(?:o|i)?stringstream\s+(?P<name>\w+)\s*[;(]")
IMBUE_RE = re.compile(r"\.imbue\s*\(\s*std::locale::classic\s*\(\s*\)\s*\)")
# The RAII guards in UltraCanvasTextUtils.h, which imbue a stream for as long
# as a writer is writing: `ClassicNumbers dotDecimal(out);` and
# `ScopedPrecision digits(out, DigitsFor(...));`. A stream handed to one of
# these is pinned to the classic locale just as surely as one that imbues
# itself, and a writer that holds one does not mention `locale::classic`
# anywhere - which is how the OBJ writer started reporting itself the day its
# private copy of the guard was replaced by the shared one.
GUARD_RE = re.compile(r"\b(?:ClassicNumbers|ScopedPrecision)\b")
STREAM_FLOAT_RE = re.compile(r"<<\s*[^;]*\b(?:\d*\.\d|[a-zA-Z_]\w*\.(?:x|y|X|Y)\b)")


def is_writer(relative: str, text: str = "") -> bool:
    return bool(WRITER_NAME_RE.search(Path(relative).name)
                or WRITER_DIR_RE.search("/" + relative)
                or SERIALIZER_DEF_RE.search(text))


def included_texts(path: Path, text: str) -> list[str]:
    """The repository headers `text` includes directly (quoted includes,
    found beside the file or under the include roots)."""
    out = []
    for name in INCLUDE_RE.findall(text):
        for base in [path.parent] + [REPO_ROOT / r for r in INCLUDE_ROOTS]:
            candidate = base / name
            if candidate.is_file():
                try:
                    out.append(candidate.read_text(encoding="utf-8", errors="replace"))
                except OSError:
                    pass
                break
    return out


def _declared(sources: list[str]) -> tuple[set[str], set[str]]:
    """(names declared float/double, names declared integral) in `sources`."""
    def names(declarators: str) -> set[str]:
        out = set()
        for piece in declarators.split(","):
            m = DECLARATOR_RE.match(piece)
            if m:
                out.add(m.group(1))
        return out

    floats: set[str] = set()
    others: set[str] = set()
    for source in sources:
        for d in FLOAT_DECL_RE.findall(source):
            floats |= names(d)
        for d in OTHER_DECL_RE.findall(source):
            others |= names(d)
    return floats, others


def float_names(path: Path, text: str) -> tuple[set[str], set[str]]:
    """(plain names, member names) known to be float or double: a plain
    name declared so in the file or a header it includes, and never as
    anything integral; a member (`run.fontSizePt`) declared so in one of those
    headers - the file's own locals say nothing about another object's
    field."""
    own_floats, own_others = _declared([text])
    head_floats, head_others = _declared(included_texts(path, text))
    plain = (own_floats | head_floats) - (own_others | head_others)
    members = head_floats - head_others
    return plain, members


def is_floatish(arg: str, floats: tuple[set[str], set[str]]) -> bool:
    if INT_CAST_RE.search(arg):
        return False
    if FLOATISH_RE.search(arg):
        return True
    last = LAST_NAME_RE.search(arg)
    if not last:
        return False
    plain, members = floats
    member_access = re.search(r"(?:\.|->)\s*\w+\s*$", arg) is not None
    return last.group(1) in (members if member_access else plain)


class Finding:
    def __init__(self, path: Path, line: int, kind: str, detail: str, symbol: str):
        self.path, self.line, self.kind = path, line, kind
        self.detail, self.symbol = detail, symbol

    @property
    def rel(self) -> str:
        try:
            return self.path.relative_to(REPO_ROOT).as_posix()
        except ValueError:
            return self.path.as_posix()

    @property
    def key(self) -> str:
        """Identity that survives edits elsewhere in the file (no line number)."""
        return f"{self.rel}::{self.kind}::{self.symbol}"

    def __str__(self) -> str:
        return f"{self.rel}:{self.line}: {self.kind}: {self.detail}"


def load_baseline(path: Path) -> set[str]:
    if not path.exists():
        return set()
    keys = set()
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].strip()
        if line:
            keys.add(line)
    return keys


BASELINE_HEADER = """\
# File-format and protocol numbers still read or written through LC_NUMERIC,
# recorded so CI can block *new* ones while these are worked off.
# Each line is <path>::<kind>::<symbol>.
#
# These are debt, not exceptions. Every one is a number crossing into a file
# format, a document, a /proc file or a wire protocol, where the decimal point
# is a '.' by definition - so on a comma-decimal desktop each is a misread
# value or a corrupted file waiting to be reported. They are listed rather
# than fixed only because 0.9.42 swept the readers it could reach and this
# check then found the rest.
#
# Do not add to this file to silence a new finding. Read with
# TryParseFloat / ParseFloatClassic and write with FormatFloatClassic
# (UltraCanvasTextUtils.h). Remove a line when its site is fixed.
#
# A site that is genuinely locale-aware - text a person typed, or a label a
# person reads - does NOT belong here either. Say so at the site and the check
# skips it without a baseline entry:
#     std::stod(text);   // locale-ok: the user typed this into the cell
#
# Regenerate with:
#     python3 scripts/check_locale_numbers.py --update-baseline
"""


def strip_line_comment_keep(text: str) -> str:
    return text


def check_file(path: Path) -> list[Finding]:
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return []

    relative = path.relative_to(REPO_ROOT).as_posix()
    lines = text.splitlines()
    findings: list[Finding] = []
    writer = is_writer(relative, text)
    floats = float_names(path, text) if writer else (set(), set())

    for number, line in enumerate(lines, start=1):
        if EXEMPT_RE.search(line):
            continue
        code = line.split("//", 1)[0]

        for m in PARSE_RE.finditer(code):
            fn = m.group("fn")
            findings.append(Finding(
                path, number, "locale-parse",
                f"{fn}() reads through LC_NUMERIC, so \"1.5\" is 1 on a "
                f"comma-decimal desktop — use TryParseFloat / ParseFloatClassic "
                f"(UltraCanvasTextUtils.h), or say why this one follows the "
                f"reader's locale with `// locale-ok: …`",
                symbol=fn))

        if not writer:
            continue

        for m in PERSON_FORMAT_RE.finditer(code):
            findings.append(Finding(
                path, number, "locale-write",
                f"UltraLocalisation::{m.group('fn')} writes as the person's "
                f"regional settings do (\"1,5\", \"28.11.2026\") - that is for "
                f"text a person reads, never a file format; use "
                f"FormatFloatClassic",
                symbol=m.group("fn")))

        if PRINTF_FLOAT_RE.search(code):
            findings.append(Finding(
                path, number, "locale-write",
                "a printf-family %f/%g/%e in a format writer renders through "
                "LC_NUMERIC — use FormatFloatClassic",
                symbol="printf"))

        for m in TO_STRING_FLOAT_RE.finditer(code):
            if is_floatish(m.group("arg"), floats):
                findings.append(Finding(
                    path, number, "locale-write",
                    "std::to_string of a float in a format writer renders "
                    "through LC_NUMERIC (1.5 becomes \"1,500000\") — use "
                    "FormatFloatClassic",
                    symbol="to_string"))

    # A stream in a writer that is never imbued, and does receive a number.
    # Skipped entirely for a file that knows the idiom somewhere - it either
    # imbues its streams, holds one of the RAII guards over them, or funnels
    # them through a helper that does, and none of the three is distinguishable
    # from the outside by looking at the `<<`.
    #
    # What this rule cannot see at all: the stream a writer is HANDED
    # (`ExportToStream(const Document&, std::ostream& out, ...)`), because its
    # locale was set by whoever constructed it, in another file. That half of
    # the problem belongs to Tests/ModelLocaleDecimalTest.cpp and
    # Tests/VectorLocaleTest.cpp, which write one document in two locales and
    # compare the bytes; a clean run here is not coverage of it.
    if writer and "locale::classic" not in text and not GUARD_RE.search(text):
        for m in STREAM_DECL_RE.finditer(text):
            name = m.group("name")
            after = text[m.end():m.end() + 4000]
            uses = re.search(rf"\b{re.escape(name)}\s*<<", after)
            imbued = (re.search(rf"\b{re.escape(name)}{IMBUE_RE.pattern}", after)
                      or re.search(rf"{GUARD_RE.pattern}\s+\w+\s*\(\s*{re.escape(name)}\b",
                                   after))
            if uses and not imbued and STREAM_FLOAT_RE.search(after):
                findings.append(Finding(
                    path, text.count("\n", 0, m.start()) + 1, "locale-write",
                    f"`{name}` is never imbued with std::locale::classic(), so "
                    f"every number it writes goes through LC_NUMERIC — this is "
                    f"how `M 1.5 2` became `M 1,5 2`, which reads back as the "
                    f"point (1, 5)",
                    symbol=name))

    return findings


def iter_sources(paths: list[Path]):
    for base in paths:
        if base.is_file():
            if base.suffix in SOURCE_SUFFIXES:
                yield base
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix not in SOURCE_SUFFIXES:
                continue
            if SKIP_PARTS & set(path.parts) or path.name in SKIP_NAMES:
                continue
            posix = "/" + path.relative_to(REPO_ROOT).as_posix()
            if any(frag in posix for frag in SKIP_DIR_FRAGMENTS):
                continue
            yield path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict", action="store_true",
                        help="exit non-zero on findings not in the baseline (CI gate)")
    parser.add_argument("--baseline", type=Path,
                        default=REPO_ROOT / "scripts" / "locale_numbers_baseline.txt",
                        help="file of sites that follow the locale on purpose")
    parser.add_argument("--no-baseline", action="store_true",
                        help="report everything, including the known sites")
    parser.add_argument("--update-baseline", action="store_true",
                        help="rewrite the baseline from the current tree and exit")
    parser.add_argument("paths", nargs="*",
                        help="files or directories to scan (default: the source roots)")
    args = parser.parse_args()

    if args.paths:
        roots = [Path(p).resolve() for p in args.paths]
    else:
        roots = [REPO_ROOT / r for r in SEARCH_ROOTS]
        roots = [r for r in roots if r.exists()]

    findings: list[Finding] = []
    scanned = 0
    for path in iter_sources(roots):
        scanned += 1
        findings.extend(check_file(path))

    if args.update_baseline:
        keys = sorted({f.key for f in findings})
        args.baseline.write_text(
            BASELINE_HEADER + "\n".join(keys) + ("\n" if keys else ""),
            encoding="utf-8")
        print(f"check_locale_numbers: wrote {len(keys)} entries to "
              f"{args.baseline.relative_to(REPO_ROOT)}.")
        return 0

    baseline = set() if args.no_baseline else load_baseline(args.baseline)
    fresh = [f for f in findings if f.key not in baseline]

    for finding in fresh:
        print(finding)

    if fresh:
        print(f"\n{len(fresh)} locale-dependent number(s) in {scanned} files.\n"
              "Numbers in a file format or a wire protocol are dot-decimal "
              "(AGENTS.md): read them with TryParseFloat / ParseFloatClassic "
              "and write them with FormatFloatClassic. If this one really is "
              "text a person typed or reads, say so and it will be skipped:\n"
              "    std::stod(text);   // locale-ok: the user typed this")
        return 1 if args.strict else 0

    known = len(findings)
    if known:
        print(f"check_locale_numbers: no new findings ({scanned} files; "
              f"{known} baselined site{'' if known == 1 else 's'} still to fix "
              f"- see {args.baseline.name}).")
    else:
        print(f"check_locale_numbers: clean ({scanned} files).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
