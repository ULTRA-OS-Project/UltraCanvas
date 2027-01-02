"""Writes the labels of the desk (desk/texts.py) into UltraAdminSupport's
source, from where scripts/extract_ui_strings.py takes them to the
translators. Run it in the repository after a label was added or changed.

    python manage.py desk_texts            # writes Apps/UltraAdminSupport/ui/DeskTexts.cpp
    python manage.py desk_texts --check    # says whether it is as it should be, and writes nothing
"""

from __future__ import annotations

import sys
from pathlib import Path

from django.core.management.base import BaseCommand

from ultrastore_portal.desk import texts

FILE = Path(__file__).resolve().parents[6] / "Apps" / "UltraAdminSupport" / "ui" / "DeskTexts.cpp"
HEAD = """// Apps/UltraAdminSupport/ui/DeskTexts.cpp
// The labels of the desk: words of the portal's own, which it sends in
// English and this application shows in its reader's language.
// Written by `python manage.py desk_texts` in Server/UltraStorePortal (from
// desk/texts.py there); not by hand. A label that is not in here - of a
// portal newer than this application - is shown as it came.
// Author: UltraCanvas Framework / ULTRA OS

#include "DeskPage.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <map>

namespace UltraAdminSupport {
    using namespace UltraCanvas;

    namespace {
        using Words = std::string (*)();

        // What a state, a kind or a check is called: "Open" is what it is, not what to do.
        const std::map<std::string, Words>& Names() {
            static const std::map<std::string, Words> words = {
"""
MIDDLE = """            };
            return words;
        }

        // The rest: titles, questions, and what a button does.
        const std::map<std::string, Words>& Labels() {
            static const std::map<std::string, Words> words = {
"""
TAIL = """            };
            return words;
        }
    }

    std::string DeskText(const std::string& label) {
        for (const auto* words : {&Names(), &Labels()})
            if (const auto found = words->find(label); found != words->end()) return found->second();
        return label;
    }
}
"""


def literal(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def source() -> str:
    names, written = texts.named(), texts.labels()
    first = "".join(f'                {{{literal(text)}, [] {{ return TrC("the desk, a state or a kind", {literal(text)}); }}}},\n' for text in sorted(names))
    second = "".join(f"                {{{literal(text)}, [] {{ return Tr({literal(text)}); }}}},\n" for text in sorted(written))
    return HEAD + first + MIDDLE + second + TAIL


class Command(BaseCommand):
    help = __doc__

    def add_arguments(self, parser):
        parser.add_argument("--check", action="store_true", help="write nothing; exit 1 when the file is not as it should be")

    def handle(self, *args, **options):
        made = source()
        if options["check"]:
            if not FILE.is_file() or FILE.read_text(encoding="utf-8") != made:
                self.stderr.write(f"{FILE.name} is not up to date: run python manage.py desk_texts")
                sys.exit(1)
            return
        FILE.write_text(made, encoding="utf-8")
        self.stdout.write(f"{FILE.name}: {len(texts.named())} names, {len(texts.labels())} labels")
