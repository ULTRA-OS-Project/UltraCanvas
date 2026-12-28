#!/usr/bin/env python3
"""Generate UltraCanvas/core/UltraLocalisation/UltraLocalisationLetters.h.

UltraLocalisation::CompareText sorts names as a person reads them: "Ü" with
"u", "é" with "e", capital and small letters alike, and ContainsText searches
them so. For that it takes a letter
apart into a plain small letter and its marks. This table says how, for the
letters that are not such a plain letter themselves: Latin, Greek, Cyrillic,
Armenian, the Hebrew letters' final forms, the Arabic ones with a hamza or madda, the Indic ones with a dot
and the voiced kana. It is Unicode's canonical decomposition of the lower-case
letter, and the few letters Unicode does not take apart (ø, đ, ł, ı, ...).

The capitals of the other scripts that have some (Georgian, Cherokee, Adlam,
full-width Latin, ...) have nothing on them: they are a second, short table of
runs, each a fixed distance from its small letters.

Both properties are fixed for a letter once Unicode has it, and the blocks
below have been full for years, so the table does not depend on the Python
that writes it.

Usage:
    python3 scripts/generate_text_order_letters.py          # write the header
    python3 scripts/generate_text_order_letters.py --check  # exit 1 if stale

CI (source-checks.yml) runs --check.
"""
import sys
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "UltraCanvas" / "core" / "UltraLocalisation" / "UltraLocalisationLetters.h"

BLOCKS = [
    (0x00C0, 0x024F),   # Latin-1 Supplement, Latin Extended-A and -B
    (0x0370, 0x03FF),   # Greek
    (0x0400, 0x052F),   # Cyrillic
    (0x0531, 0x0556),   # Armenian capitals
    (0x05D0, 0x05EA),   # Hebrew
    (0x0622, 0x06D3),   # Arabic
    (0x0929, 0x095F),   # Devanagari
    (0x3040, 0x30FF),   # Hiragana, Katakana
    (0x1E00, 0x1EFF),   # Latin Extended Additional (Vietnamese)
    (0x1F00, 0x1FFF),   # Greek Extended
]

# Capitals only, all in Unicode since version 11 (2018) at the latest: an older
# or a newer Python writes the same table.
CAPITALS = [
    (0x10A0, 0x10CD),   # Georgian
    (0x13A0, 0x13F5),   # Cherokee
    (0x1C90, 0x1CBF),   # Georgian, whole words in capitals
    (0x2160, 0x216F),   # Roman numerals
    (0x24B6, 0x24CF),   # circled letters
    (0x2C00, 0x2C2E),   # Glagolitic
    (0x2C60, 0x2CF2),   # Latin Extended-C, Coptic
    (0xA640, 0xA69B),   # Cyrillic Extended-B
    (0xA722, 0xA7AD),   # Latin Extended-D
    (0xFF21, 0xFF3A),   # full-width Latin
    (0x10400, 0x10427), # Deseret
    (0x104B0, 0x104D3), # Osage
    (0x10C80, 0x10CB2), # Old Hungarian
    (0x118A0, 0x118BF), # Warang Citi
    (0x16E40, 0x16E5F), # Medefaidrin
    (0x1E900, 0x1E921), # Adlam
]

STROKE = 0x0338         # a letter with a stroke, as if the stroke were a mark
VARIANT = 0x0337        # another form of a letter
NOT_TAKEN_APART = {
    "ø": ("o", STROKE), "ł": ("l", STROKE), "đ": ("d", STROKE), "ħ": ("h", STROKE),
    "ŧ": ("t", STROKE), "ƶ": ("z", STROKE), "ƀ": ("b", STROKE), "ǥ": ("g", STROKE),
    "ð": ("d", VARIANT), "ı": ("i", VARIANT), "ſ": ("s", VARIANT), "ŋ": ("n", VARIANT),
    "ĸ": ("q", VARIANT), "ŀ": ("l", VARIANT), "ς": ("σ", None),
    "ך": ("כ", VARIANT), "ם": ("מ", VARIANT), "ן": ("נ", VARIANT), "ף": ("פ", VARIANT), "ץ": ("צ", VARIANT),
}


def taken_apart(cp):
    """(small letter, its marks), or None when the letter is one itself."""
    parts = unicodedata.normalize("NFD", chr(cp).lower())
    letter, marks = parts[0], [ord(c) for c in parts[1:]]
    if letter in NOT_TAKEN_APART:
        letter, mark = NOT_TAKEN_APART[letter]
        if mark:
            marks.insert(0, mark)
    if ord(letter) == cp and not marks:
        return None
    if len(marks) > 3 or any(m > 0xFFFF for m in marks):
        raise SystemExit(f"U+{cp:04X} has more than the table holds")
    return ord(letter), sorted(marks)


def capital_runs():
    """[first, last, step, distance to the small letter], sorted."""
    runs = []
    for first, last in sorted(CAPITALS):
        for cp in range(first, last + 1):
            small = chr(cp).lower()
            if small == chr(cp):
                continue
            distance = ord(small) - cp
            run = runs[-1] if runs else None
            if run and run[3] == distance and (cp - run[1] == run[2] or (run[0] == run[1] and cp - run[1] <= 2)):
                run[1], run[2] = cp, cp - run[1]
            else:
                runs.append([cp, cp, 1, distance])
    return runs


def header():
    rows = []
    for first, last in sorted(BLOCKS):
        for cp in range(first, last + 1):
            if unicodedata.category(chr(cp))[0] != "L":
                continue
            found = taken_apart(cp)
            if found:
                letter, marks = found
                marks = marks + [0] * (3 - len(marks))
                rows.append(f"{{0x{cp:04X}, 0x{letter:04X}, {{{', '.join(f'0x{m:04X}' if m else '0' for m in marks)}}}}}")
    lines = [
        "// core/UltraLocalisation/UltraLocalisationLetters.h",
        "// GENERATED by scripts/generate_text_order_letters.py - do not edit.",
        "// What a letter is for UltraLocalisation::CompareText and ContainsText: a plain",
        "// small letter and its marks (accents, dots, strokes; ascending, 0 for none). Sorted by letter.",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace UltraCanvas::LocalisationDetail {",
        "",
        "struct LetterParts { uint16_t letter; uint16_t plain; uint16_t marks[3]; };",
        "",
        "inline constexpr LetterParts kLetterParts[] = {",
    ]
    for i in range(0, len(rows), 3):
        lines.append("    " + ", ".join(rows[i:i + 3]) + ",")
    lines += [
        "};",
        "",
        "// The capitals of the scripts not in it: every step-th character from first to",
        "// last is `distance` before its small letter. Sorted by first.",
        "struct CapitalRun { char32_t first; char32_t last; int32_t step; int32_t distance; };",
        "",
        "inline constexpr CapitalRun kCapitalRuns[] = {",
    ]
    runs = [f"{{0x{first:04X}, 0x{last:04X}, {step}, {distance}}}" for first, last, step, distance in capital_runs()]
    for i in range(0, len(runs), 4):
        lines.append("    " + ", ".join(runs[i:i + 4]) + ",")
    lines += ["};", "", "}  // namespace UltraCanvas::LocalisationDetail", ""]
    return "\n".join(lines)


def main():
    text = header()
    if "--check" in sys.argv[1:]:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
            print(f"{OUT.relative_to(ROOT)} is stale: run python3 scripts/generate_text_order_letters.py")
            return 1
        print("generate_text_order_letters: current")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"wrote {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
