#!/usr/bin/env python3
"""Check the translation catalogues under media/locale/ (CI gate).

Docs/UltraCanvas/UltraCanvasLocalisationProposal.md §8. For every language
folder but en, every <Set>.json and base/<Base>.json:

- it parses, and is a JSON object;
- it holds no key twice: a JSON parser keeps the later entry and says
  nothing, so the earlier one is a translation nobody sees - and two
  branches that each add the same text to an unsorted catalogue merge into
  exactly that (the English catalogues are held to this too). A pull
  request is failed for it; on main, where it can only come from two clean
  pull requests meeting, --duplicates note reports it without failing and
  .github/workflows/locale-dedupe.yml removes the earlier entry;
- every key is in the matching English source catalogue (a key the
  source no longer has is stale: a changed English string wants a new
  translation, not an old one under a key nobody looks up). Where the
  text has not gone but moved - the standard set or one of the
  application's base sets has it now, because another program came to use
  it too, so the application's English catalogue lists it under
  "@inherited" - the finding says so and names the two ways out: remove
  the entry, or give the application's text an entry of its own (TrC);
- a placeholder ({0}, {1}, {n}) in the source is in the translation;
- a plural entry has every category the language's plural rule needs
  (the table mirrors UltraLocalisation::PluralCategory);
- it repeats no entry of a set below it - an application's set against
  its bases and the standard set, a base set against the standard set -
  with the same translation: that is the maintenance the layers exist to
  end;
- "@bases" names base sets that exist.

And every language translates every entry of the English standard set
(media/locale/en/Standard.json): a key it lacks would show in English to
everyone using it. A regional variant counts what its parent language has
(pt-BR takes pt's), as the runtime's fallback walk does. A pull request
that adds a Tr() text to the standard set brings its translations with it
- scripts/translate_catalogue.py drafts them.

With --base <ref> the same holds for every other set, for the texts the
branch adds: a key of an application's or a base set's English catalogue
that the merge base with <ref> did not have, and that a language can show no
translation for - not in the set, not in the sets below it, not in its parent
language - is a finding. So a text that lands brings its translations in
every language, as a standard one does; what was missing before the branch
is not held against it. Without --base, and for those older gaps, the check
only counts: one note per set that still lacks entries.
scripts/locale_gaps.py lists them, writes a work list per language and
merges the translations back.

And the English catalogues are in sync with the sources
(extract_ui_strings.py --check). A collision between two of an
application's base sets - one key, two translations - is reported, not
failed: the application's order decides, and the report is how the two
converge.

Findings that predate the check are in scripts/locale_catalogues_baseline.txt;
--strict fails on a finding not in it; --update-baseline rewrites it from
the tree (the file only shrinks).

    python3 scripts/check_locale_catalogues.py --strict
    python3 scripts/check_locale_catalogues.py --strict --base origin/main
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOCALE = ROOT / "media" / "locale"
BASELINE = ROOT / "scripts" / "locale_catalogues_baseline.txt"
PLACEHOLDER = re.compile(r"\{(\d+|n)\}")

# The categories each language's integer plural rule can produce, by base
# language; everything else is one/other.
CATEGORIES = {
    "ja": ["other"], "zh": ["other"], "yue": ["other"], "ko": ["other"], "th": ["other"], "vi": ["other"],
    "id": ["other"], "ms": ["other"], "my": ["other"], "km": ["other"], "lo": ["other"], "jv": ["other"],
    "ig": ["other"], "yo": ["other"], "bo": ["other"], "dz": ["other"], "ii": ["other"],
    "ru": ["one", "few", "many"], "uk": ["one", "few", "many"], "be": ["one", "few", "many"],
    "pl": ["one", "few", "many"], "cs": ["one", "few", "other"], "sk": ["one", "few", "other"],
    "ro": ["one", "few", "other"], "lt": ["one", "few", "other"], "lv": ["zero", "one", "other"],
    "hr": ["one", "few", "other"], "sr": ["one", "few", "other"], "bs": ["one", "few", "other"],
    "sl": ["one", "two", "few", "other"], "ga": ["one", "two", "few", "many", "other"],
    "ar": ["zero", "one", "two", "few", "many", "other"], "he": ["one", "two", "many", "other"],
    "cy": ["zero", "one", "two", "few", "many", "other"], "mt": ["one", "few", "many", "other"],
    "gd": ["one", "two", "few", "other"], "br": ["one", "two", "few", "many", "other"],
    "shi": ["one", "few", "other"], "gv": ["one", "two", "few", "other"],
    "kw": ["zero", "one", "two", "few", "many", "other"], "ksh": ["zero", "one", "other"], "lag": ["zero", "one", "other"],
    "iu": ["one", "two", "other"], "se": ["one", "two", "other"], "naq": ["one", "two", "other"],
}


class Finding:
    def __init__(self, path: Path, message: str):
        self.path = path
        self.message = message

    @property
    def key(self) -> str:
        return "%s::%s" % (self.path.relative_to(ROOT).as_posix(), self.message)


def duplicate_keys(text: str) -> list:
    """The keys a JSON text holds twice in one object: (key, earlier value,
    later value); a plural entry's forms are looked at too (a form held
    twice is reported by its own name, "one", "other"). A JSON parser keeps the later entry and
    says nothing, and so does the program (UltraLocalisation reads into a
    map), so the earlier one is a line that looks like a translation and is
    never shown. Raises ValueError for a text that is not JSON."""
    found = []

    def pairs(items):
        seen = {}
        for key, value in items:
            if key in seen:
                found.append((key, seen[key], value))
            seen[key] = value
        return seen

    json.loads(text, object_pairs_hook=pairs)
    return found


def read(path: Path, findings):
    try:
        text = path.read_text(encoding="utf-8")
        data = json.loads(text)
    except (OSError, ValueError) as err:
        findings.append(Finding(path, "does not parse: %s" % err))
        return None
    for key, earlier, later in duplicate_keys(text):
        findings.append(Finding(path, "duplicate key: %r is in the file twice, %s - the program reads the later "
                                      "entry; python3 scripts/locale_gaps.py dedupe removes the earlier one"
                                      % (key, "with the same text" if earlier == later
                                         else "as %s and as %s" % (json.dumps(earlier, ensure_ascii=False),
                                                                   json.dumps(later, ensure_ascii=False)))))
    if not isinstance(data, dict):
        findings.append(Finding(path, "is not a JSON object"))
        return None
    return data


def entries_of(data: dict) -> dict:
    return {k: v for k, v in data.items() if not k.startswith("@")}


def base_language(tag: str) -> str:
    return tag.split("-")[0].lower()


def stale_message(key: str, shared: dict) -> str:
    """The finding for a key the set's English catalogue does not have.
    `shared` is {key: name of the English set below that has it}: a key
    found there has not gone, it moved - another program came to use the
    same text, so it now lives in the shared set and this catalogue's entry
    is no longer looked up. That is a different repair from a text the
    source dropped, and the message names it."""
    if key in shared:
        return ("stale key: %r is now a text of the %s set, shared with other programs, so this entry "
                "is no longer read: remove it (the shared translation shows) - or, where this program "
                "means something else by it, give the text its own entry: TrC(\"<context>\", ...) in "
                "the source, and rename this key to \"<context>|%s\" in every language"
                % (key, shared[key], key))
    return "stale key: %r is not in the English source catalogue" % key


def check_file(path: Path, lang: str, source: dict, below: list, findings, notes, shared: dict = None):
    data = read(path, findings)
    if data is None:
        return
    entries = entries_of(data)
    for key, value in entries.items():
        if key not in source:
            findings.append(Finding(path, stale_message(key, shared or {})))
            continue
        src = source[key]
        src_text = src if isinstance(src, str) else " ".join(src.values())
        wanted = set(PLACEHOLDER.findall(src_text))
        if isinstance(value, str):
            if isinstance(src, dict):
                if base_language(lang) not in CATEGORIES or CATEGORIES[base_language(lang)] != ["other"]:
                    findings.append(Finding(path, "plural entry %r is a plain string" % key))
            have = set(PLACEHOLDER.findall(value))
            for p in sorted(wanted - have):
                findings.append(Finding(path, "placeholder {%s} of %r is missing from the translation" % (p, key)))
        elif isinstance(value, dict):
            if not isinstance(src, dict):
                findings.append(Finding(path, "%r is a plural object but a plain entry in the source" % key))
            needed = CATEGORIES.get(base_language(lang), ["one", "other"])
            for category in needed:
                if category not in value:
                    findings.append(Finding(path, "plural entry %r lacks the %r form the language needs" % (key, category)))
            for category, form in value.items():
                if isinstance(form, str) and "{n}" in src_text and "{n}" not in form:
                    findings.append(Finding(path, "placeholder {n} of %r is missing from its %r form" % (key, category)))
        else:
            findings.append(Finding(path, "%r is neither a string nor a plural object" % key))
        for name, lower in below:
            if key in lower and lower[key] == value:
                findings.append(Finding(path, "%r repeats the %s set's translation" % (key, name)))
    return data


def keys_at(ref: str) -> dict:
    """{set name: its keys} of the English catalogues at the merge base of
    `ref` and HEAD; None when git cannot say (no repository, an unknown ref)."""
    def git(*args):
        return subprocess.run(["git", "-C", str(ROOT)] + list(args), capture_output=True, text=True)
    base = git("merge-base", ref, "HEAD")
    if base.returncode != 0:
        return None
    commit = base.stdout.strip()
    prefix = (LOCALE / "en").relative_to(ROOT).as_posix() + "/"
    listing = git("ls-tree", "-r", "--name-only", commit, "--", prefix)
    if listing.returncode != 0:
        return None
    old = {}
    for line in listing.stdout.splitlines():
        if not line.endswith(".json"):
            continue
        shown = git("show", "%s:%s" % (commit, line))
        try:
            data = json.loads(shown.stdout) if shown.returncode == 0 else {}
        except ValueError:
            data = {}
        old[line[len(prefix):-len(".json")]] = set(entries_of(data)) if isinstance(data, dict) else set()
    return old


def new_untranslated(missing: dict, old: dict) -> list:
    """Of `missing` ({lang: {set: {key: English}}}, locale_gaps.gaps), the
    entries of sets other than the standard one whose key `old` ({set: keys}
    at the merge base) does not have: (lang, set, key), sorted."""
    fresh = []
    for lang, per_set in missing.items():
        for name, entries in per_set.items():
            if name == "Standard":
                continue
            before = old.get(name, set())
            fresh += [(lang, name, key) for key in entries if key not in before]
    return sorted(fresh)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument("--strict", action="store_true", help="exit non-zero on findings not in the baseline")
    parser.add_argument("--baseline", type=Path, default=BASELINE)
    parser.add_argument("--update-baseline", action="store_true", help="rewrite the baseline from the tree and exit")
    parser.add_argument("--no-sync", action="store_true", help="skip the extraction sync check")
    parser.add_argument("--duplicates", choices=("fail", "note"), default="fail",
                        help="a key a catalogue holds twice: a finding (the default, and what a pull "
                             "request is held to), or only a note - for the run on main, where "
                             "locale-dedupe.yml removes the earlier entry in a commit of its own")
    parser.add_argument("--base", metavar="REF",
                        help="also fail on a text the branch adds to any set and a language cannot "
                             "show translated (e.g. --base origin/main)")
    args = parser.parse_args()

    findings, notes = [], []
    en = LOCALE / "en"
    sources = {}
    base_sources = {}
    if en.exists():
        for path in sorted(en.glob("*.json")):
            data = read(path, findings)
            if data is not None:
                sources[path.stem] = entries_of(data)
        for path in sorted((en / "base").glob("*.json")) if (en / "base").exists() else []:
            data = read(path, findings)
            if data is not None:
                base_sources[path.stem] = entries_of(data)
        # An application's en catalogue naming a base that does not exist
        for path in sorted(en.glob("*.json")):
            data = read(path, [])
            for base in (data or {}).get("@bases", []):
                if base not in base_sources:
                    findings.append(Finding(path, "@bases names %r, which has no base set" % base))

    for folder in sorted(LOCALE.iterdir()) if LOCALE.exists() else []:
        if not folder.is_dir() or folder.name == "en":
            continue
        lang = folder.name
        standard = read(folder / "Standard.json", []) if (folder / "Standard.json").exists() else {}
        standard_entries = entries_of(standard or {})
        bases = {}
        if (folder / "base").exists():
            for path in sorted((folder / "base").glob("*.json")):
                data = check_file(path, lang, base_sources.get(path.stem, {}), [("standard", standard_entries)], findings, notes,
                                  shared={key: "standard" for key in sources.get("Standard", {})})
                if data is not None:
                    bases[path.stem] = entries_of(data)
        for path in sorted(folder.glob("*.json")):
            name = path.stem
            if name == "Standard":
                check_file(path, lang, sources.get("Standard", {}), [], findings, notes)
                continue
            en_data = read(en / (name + ".json"), []) if (en / (name + ".json")).exists() else {}
            app_bases = (en_data or {}).get("@bases", [])
            below = [("base " + b, bases.get(b, {})) for b in app_bases] + [("standard", standard_entries)]
            # where the English sets below have a key: the first of the lookup order
            shared = {}
            for set_name, keys in [("base " + b, base_sources.get(b, {})) for b in app_bases] + [("standard", sources.get("Standard", {}))]:
                for key in keys:
                    shared.setdefault(key, set_name)
            check_file(path, lang, sources.get(name, {}), below, findings, notes, shared=shared)
            # collisions between the application's bases
            seen = {}
            for b in app_bases:
                for key, value in bases.get(b, {}).items():
                    if key in seen and seen[key][1] != value:
                        notes.append("%s: %r differs between base sets %s and %s (the first named wins)"
                                     % (path.relative_to(ROOT).as_posix(), key, seen[key][0], b))
                    seen.setdefault(key, (b, value))

    # Every language translates the whole standard set: an English entry a
    # language lacks shows in English to every person using it, in every
    # application. A regional variant (pt-BR) holds only what differs, so
    # what its parent (pt) has counts for it, as the runtime's fallback
    # walk reads it.
    en_standard = sources.get("Standard", {})
    for folder in sorted(LOCALE.iterdir()) if LOCALE.exists() else []:
        if not folder.is_dir() or folder.name == "en":
            continue
        path = folder / "Standard.json"
        have = set()
        parts = folder.name.split("-")
        for depth in range(len(parts), 0, -1):
            tag_file = LOCALE / "-".join(parts[:depth]) / "Standard.json"
            if tag_file.exists():
                have |= set(entries_of(read(tag_file, []) or {}))
        for key in en_standard:
            if key not in have:
                findings.append(Finding(path, "untranslated: %r is in the English standard set" % key))

    # Every other set: the texts this branch adds must come translated too
    # (--base); what was missing before it is counted, one note per set.
    import locale_gaps  # here, not at the top: it takes its tables from this module
    missing = locale_gaps.gaps(LOCALE)
    if args.base:
        old = keys_at(args.base)
        if old is None:
            notes.append("--base %s: git could not name the merge base, so new texts were not checked" % args.base)
        else:
            for lang, name, key in new_untranslated(missing, old):
                findings.append(Finding(LOCALE / lang / (name + ".json"),
                                        "untranslated: %r is new in the English %s set" % (key, name)))
    lacking = {}
    for lang, per_set in missing.items():
        if locale_gaps.is_variant(LOCALE, lang):
            continue
        for name, entries in per_set.items():
            if name != "Standard":
                lacking.setdefault(name, []).append(len(entries))
    for name in sorted(lacking):
        notes.append("%s: up to %d text(s) show in English in %d language(s) - python3 scripts/locale_gaps.py list --set %s"
                     % (name, max(lacking[name]), len(lacking[name]), name))

    if not args.no_sync and not args.update_baseline:
        sync = subprocess.run([sys.executable, str(ROOT / "scripts" / "extract_ui_strings.py"), "--check"],
                              capture_output=True, text=True)
        if sync.returncode != 0:
            for line in sync.stdout.splitlines():
                if line.startswith("would rewrite "):
                    findings.append(Finding(ROOT / line[len("would rewrite "):], "out of date: run python3 scripts/extract_ui_strings.py"))

    if args.update_baseline:
        keys = sorted(f.key for f in findings)
        header = ("# Findings of scripts/check_locale_catalogues.py that predate the CI check,\n"
                  "# so it can block new ones. One per line: <file>::<message>. Only shrinks.\n"
                  "# Regenerate with: python3 scripts/check_locale_catalogues.py --update-baseline\n")
        args.baseline.write_text(header + "".join(k + "\n" for k in keys), encoding="utf-8")
        print("check_locale_catalogues: wrote %d entries to %s" % (len(keys), args.baseline.relative_to(ROOT)))
        return 0

    baseline = set()
    if args.baseline.exists():
        baseline = {l.strip() for l in args.baseline.read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")}
    if args.duplicates == "note":
        # two pull requests that were each clean can merge into a duplicate:
        # on main that is repaired by a job, not held against the commit
        notes += ["%s: %s" % (f.path.relative_to(ROOT).as_posix(), f.message)
                  for f in findings if f.message.startswith("duplicate key:")]
        findings = [f for f in findings if not f.message.startswith("duplicate key:")]
    fresh = [f for f in findings if f.key not in baseline]
    for note in notes:
        print("note: " + note)
    for f in (fresh if args.strict else findings):
        print("%s: %s" % (f.path.relative_to(ROOT).as_posix(), f.message))
    if args.strict:
        if fresh:
            print("check_locale_catalogues: %d new finding(s)" % len(fresh))
            return 1
        print("check_locale_catalogues: no new findings (%d baselined)" % (len(findings)))
        return 0
    print("check_locale_catalogues: %d finding(s), %d note(s)" % (len(findings), len(notes)))
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
