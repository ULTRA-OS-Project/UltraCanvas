#!/usr/bin/env python3
"""What scripts/locale_gaps.py counts as a text a language lacks, what it
accepts as a translation, and how it puts one into a catalogue; and the rule
scripts/check_locale_catalogues.py --base holds a branch to: a text it adds
comes translated. Run with

    python3 -m unittest discover -s scripts/tests -v

which .github/workflows/source-checks.yml does.
"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import check_locale_catalogues as checker  # noqa: E402
import locale_gaps  # noqa: E402


def write(path: Path, data: dict):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


class Catalogues(unittest.TestCase):
    """A small media/locale: an application with one base set, three
    languages, one of them a regional variant."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.locale = Path(self.folder.name)
        write(self.locale / "en" / "Standard.json", {"@language": "en", "Save": "Save", "Cancel": "Cancel"})
        write(self.locale / "en" / "base" / "Text.json", {"Bold": "Bold", "Save": "Save"})
        write(self.locale / "en" / "Editor.json", {
            "@language": "en", "@bases": ["Text"],
            "Bold": "Bold", "Word count": "Word count", "Open...": "Open...",
            "{0} of {1}": "{0} of {1}", "unit|Second": "Second",
            "1 page": {"one": "{n} page", "other": "{n} pages"}})
        write(self.locale / "pt" / "Standard.json", {"@language": "pt", "Save": "Guardar", "Cancel": "Cancelar"})
        write(self.locale / "pt" / "base" / "Text.json", {"Bold": "Negrito"})
        write(self.locale / "pt" / "Editor.json", {"@language": "pt", "Word count": "Contagem de palavras"})
        write(self.locale / "pt-BR" / "Standard.json", {"@language": "pt-BR", "Save": "Salvar"})
        write(self.locale / "pl" / "Standard.json", {"@language": "pl", "Save": "Zapisz", "Cancel": "Anuluj"})

    def tearDown(self):
        self.folder.cleanup()

    def test_a_text_a_lower_set_translates_is_not_missing(self):
        missing = locale_gaps.gaps(self.locale, ["pt"])["pt"]
        self.assertNotIn("Bold", missing["Editor"])            # the base set Text has it
        self.assertNotIn("Word count", missing["Editor"])       # the set itself has it
        self.assertEqual(sorted(missing["Editor"]), ["1 page", "Open...", "unit|Second", "{0} of {1}"])
        self.assertNotIn("base/Text", missing)                  # "Save" comes from the standard set

    def test_a_variant_takes_its_parents_entries(self):
        self.assertTrue(locale_gaps.is_variant(self.locale, "pt-BR"))
        self.assertFalse(locale_gaps.is_variant(self.locale, "pl"))
        missing = locale_gaps.gaps(self.locale, ["pt-BR"])["pt-BR"]
        self.assertNotIn("Standard", missing)                   # Cancel is pt's
        self.assertEqual(sorted(missing["Editor"]), ["1 page", "Open...", "unit|Second", "{0} of {1}"])

    def test_a_language_without_the_set_lacks_all_of_it(self):
        missing = locale_gaps.gaps(self.locale, ["pl"])["pl"]
        self.assertEqual(len(missing["Editor"]), 6)
        self.assertEqual(sorted(missing["base/Text"]), ["Bold"])

    def test_what_a_translation_is_held_to(self):
        check = locale_gaps.check_value
        self.assertEqual(check("pl", "{0} of {1}", "{0} of {1}", "{0} z {1}"), [])
        self.assertTrue(check("pl", "{0} of {1}", "{0} of {1}", "{0} z"))                 # {1} lost
        self.assertTrue(check("pl", "Open...", "Open...", "Otwórz"))                      # the dots
        self.assertEqual(check("pl", "Open...", "Open...", "Otwórz…"), [])
        self.assertTrue(check("pl", "unit|Second", "Second", "unit|Sekunda"))             # context copied
        self.assertTrue(check("pl", "Word count", "Word count", " Liczba słów"))          # a blank in front
        self.assertTrue(check("pl", "Word count", "Word count", ""))
        plural = {"one": "{n} page", "other": "{n} pages"}
        self.assertEqual(check("pl", "1 page", plural, {"one": "{n} strona", "few": "{n} strony", "many": "{n} stron"}), [])
        self.assertTrue(check("pl", "1 page", plural, {"one": "{n} strona", "other": "{n} stron"}))   # few, many
        self.assertTrue(check("pl", "1 page", plural, {"one": "1 strona", "few": "{n} strony", "many": "{n} stron"}))
        self.assertEqual(check("ja", "1 page", plural, "{n} ページ"), [])                 # one form: a plain text will do
        self.assertTrue(check("pl", "1 page", plural, "{n} stron"))

    def test_export_check_and_merge(self):
        work = self.locale / "work"
        locale_gaps.main(["--locale", str(self.locale), "export", str(work), "--lang", "pl"])
        todo = json.loads((work / "pl.json").read_text(encoding="utf-8"))
        self.assertEqual(sorted(todo), ["Editor", "base/Text"])
        todo["base/Text"]["Bold"] = "Pogrubienie"
        todo["Editor"] = {"Word count": "Liczba słów", "Open...": "Otwórz...", "{0} of {1}": "{0} z {1}",
                          "unit|Second": "Sekunda", "Bold": "Pogrubienie",
                          "1 page": {"one": "{n} strona", "few": "{n} strony", "many": "{n} stron"}}
        (work / "pl.json").write_text(json.dumps(todo, ensure_ascii=False), encoding="utf-8")
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "check", str(work), "pl"]), 0)
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pl"]), 0)
        merged = json.loads((self.locale / "pl" / "Editor.json").read_text(encoding="utf-8"))
        self.assertEqual(list(merged)[:2], ["@language", "@translated-by"])       # a new catalogue gets its header
        keys = [k for k in merged if not k.startswith("@")]
        self.assertEqual(keys, sorted(keys, key=str.lower))                       # sorted as the catalogues are
        self.assertEqual(locale_gaps.gaps(self.locale, ["pl"])["pl"], {})

    def test_merge_refuses_a_broken_work_list_and_keeps_what_is_there(self):
        work = self.locale / "work"
        write(work / "pt.json", {"Editor": {"Word count": "Outra coisa", "{0} of {1}": "{0} de"}})
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pt"]), 1)
        write(work / "pt.json", {"Editor": {"Word count": "Outra coisa", "{0} of {1}": "{0} de {1}"}})
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pt"]), 0)
        merged = json.loads((self.locale / "pt" / "Editor.json").read_text(encoding="utf-8"))
        self.assertEqual(merged["Word count"], "Contagem de palavras")           # not overwritten without --replace
        self.assertEqual(merged["{0} of {1}"], "{0} de {1}")
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pt", "--replace"]), 0)
        merged = json.loads((self.locale / "pt" / "Editor.json").read_text(encoding="utf-8"))
        self.assertEqual(merged["Word count"], "Outra coisa")

    def test_merge_refuses_a_catalogue_that_holds_a_key_twice(self):
        # merging used to rewrite this file from its parsed form: the later
        # "Cancel" stayed, the earlier translation went without a word
        path = self.locale / "pl" / "Standard.json"
        path.write_text('{\n  "@language": "pl",\n  "Cancel": "Anuluj",\n  "Save": "Zapisz",\n'
                        '  "Cancel": "Cancel"\n}\n', encoding="utf-8")
        before = path.read_bytes()
        work = self.locale / "work"
        write(self.locale / "en" / "Standard.json",
              {"@language": "en", "Save": "Save", "Cancel": "Cancel", "Close": "Close"})
        write(work / "pl.json", {"Standard": {"Close": "Zamknij"}})
        self.assertEqual(locale_gaps.keys_held_twice(path), [("Cancel", "Anuluj", "Cancel")])
        problems, ready = locale_gaps.check_work(self.locale, work, "pl", False)
        self.assertEqual(len(problems), 1)
        self.assertIn("'Cancel' is in pl/Standard.json twice, as \"Anuluj\" and as \"Cancel\"", problems[0])
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "check", str(work), "pl"]), 1)
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pl"]), 1)
        self.assertEqual(path.read_bytes(), before)                               # not written
        # one of the two removed, it merges and keeps the translation
        write(path, {"@language": "pl", "Cancel": "Anuluj", "Save": "Zapisz"})
        self.assertEqual(locale_gaps.keys_held_twice(path), [])
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "merge", str(work), "pl"]), 0)
        merged = json.loads(path.read_text(encoding="utf-8"))
        self.assertEqual((merged["Close"], merged["Cancel"]), ("Zamknij", "Anuluj"))

    def test_only_what_a_branch_adds_is_held_against_it(self):
        missing = locale_gaps.gaps(self.locale, ["pl", "pt"])
        before = {"Editor": {"Bold", "Word count", "Open...", "{0} of {1}"}, "base/Text": {"Bold", "Save"}}
        fresh = checker.new_untranslated(missing, before)
        self.assertEqual(fresh, [("pl", "Editor", "1 page"), ("pl", "Editor", "unit|Second"),
                                 ("pt", "Editor", "1 page"), ("pt", "Editor", "unit|Second")])
        # a set the base did not have at all: every text of it is new
        self.assertEqual(len(checker.new_untranslated(missing, {})), 6 + 1 + 4)
        # the standard set has its own rule (every text, whenever it landed)
        self.assertEqual(checker.new_untranslated({"pl": {"Standard": {"Save": "Save"}}}, {}), [])

    def test_a_catalogue_out_of_order_keeps_its_order_and_takes_new_keys_in_place(self):
        # a standard catalogue other tools appended to: sorting it whole to
        # add a key would move every line after the first one out of place
        path = self.locale / "pl" / "Standard.json"
        write(path, {"@language": "pl", "Save": "Zapisz", "Cancel": "Anuluj", "Zoom": "Powiększenie", "Bold": "Pogrubienie"})
        data = json.loads(path.read_text(encoding="utf-8"))
        data.update({"Copy": "Kopiuj", "save as": "zapisz jako", "Apply": "Zastosuj"})
        locale_gaps.write_catalogue(path, "pl", data)
        keys = list(json.loads(path.read_text(encoding="utf-8")))
        self.assertEqual(keys, ["@language", "Apply", "Save", "save as", "Cancel", "Copy", "Zoom", "Bold"])
        # one in order is written in order, as before
        path = self.locale / "pl" / "Other.json"
        write(path, {"@language": "pl", "Bold": "Pogrubienie", "Save": "Zapisz"})
        locale_gaps.write_catalogue(path, "pl", {"@language": "pl", "Save": "Zapisz", "Bold": "Pogrubienie", "cancel": "anuluj"})
        self.assertEqual(list(json.loads(path.read_text(encoding="utf-8"))), ["@language", "Bold", "cancel", "Save"])

    def test_a_key_held_twice_is_found_and_dedupe_keeps_the_later_entry(self):
        # what two branches that each add "Interlaced" merge into: a file a
        # JSON parser reads without a word, keeping the later entry
        path = self.locale / "pl" / "Standard.json"
        path.write_text('{\n  "@language": "pl",\n  "Save": "Zapisz",\n  "Interlaced": "Z przeplotem",\n'
                        '  "Cancel": "Anuluj",\n  "Interlaced": "Przeplatany",\n  "Save": "Zapisz",\n'
                        '  "1 page": {"one": "{n} strona", "other": "{n} stron", "one": "{n} str."}\n}\n',
                        encoding="utf-8")
        twice = checker.duplicate_keys(path.read_text(encoding="utf-8"))
        self.assertEqual(sorted(twice), [("Interlaced", "Z przeplotem", "Przeplatany"),
                                         ("Save", "Zapisz", "Zapisz"),
                                         ("one", "{n} strona", "{n} str.")])
        findings = []
        self.assertIsNotNone(checker.read(path, findings))
        messages = sorted(f.message for f in findings)
        self.assertEqual(len(messages), 3)
        self.assertTrue(messages[0].startswith(
            "duplicate key: 'Interlaced' is in the file twice, as \"Z przeplotem\" and as \"Przeplatany\""))
        self.assertIn("with the same text", messages[1])
        self.assertIn("locale_gaps.py dedupe", messages[0])
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "dedupe"]), 0)
        text = path.read_text(encoding="utf-8")
        self.assertEqual(checker.duplicate_keys(text), [])
        data = json.loads(text)
        self.assertEqual(list(data), ["@language", "Save", "Interlaced", "Cancel", "1 page"])   # places kept
        self.assertEqual(data["Interlaced"], "Przeplatany")                                      # the later entry
        self.assertEqual(data["1 page"], {"one": "{n} str.", "other": "{n} stron"})
        # a catalogue without one is not touched
        other = self.locale / "pt" / "Editor.json"
        before = other.read_bytes()
        self.assertEqual(locale_gaps.main(["--locale", str(self.locale), "dedupe"]), 0)
        self.assertEqual(other.read_bytes(), before)

    def test_a_text_that_moved_to_a_shared_set_is_named_as_moved(self):
        # "Pinned" was the application's own text until another program used
        # it too and it went into the standard set: the translations' entries
        # are stale, but the repair is not "the text is gone"
        path = self.locale / "pt" / "Editor.json"
        write(path, {"Word count": "Contagem de palavras", "Pinned": "Fixadas", "Gone": "Foi"})
        source = {"Word count": "Word count"}
        findings = []
        checker.check_file(path, "pt", source, [], findings, [], shared={"Pinned": "standard"})
        messages = sorted(f.message for f in findings)
        self.assertEqual(len(messages), 2)
        self.assertEqual(messages[0], "stale key: 'Gone' is not in the English source catalogue")
        self.assertTrue(messages[1].startswith("stale key: 'Pinned' is now a text of the standard set"))
        self.assertIn("remove it", messages[1])
        self.assertIn('TrC("<context>", ...)', messages[1])
        self.assertIn('"<context>|Pinned"', messages[1])
        # without the table of shared texts every stale key reads as before
        findings = []
        checker.check_file(path, "pt", source, [], findings, [])
        self.assertEqual(sorted(f.message for f in findings),
                         ["stale key: 'Gone' is not in the English source catalogue",
                          "stale key: 'Pinned' is not in the English source catalogue"])


if __name__ == "__main__":
    unittest.main()
