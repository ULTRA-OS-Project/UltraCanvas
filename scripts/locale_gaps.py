#!/usr/bin/env python3
"""The texts a language's catalogues lack, and the way to fill them in.

A text an application shows through Tr() is a key of media/locale/en/<Set>.json
(written by extract_ui_strings.py). A language shows it in English until its
own media/locale/<lang>/<Set>.json has an entry for the key. This script says
which entries are missing, hands them out as work lists, and puts finished
translations back:

    python3 scripts/locale_gaps.py list                    # how many, per set
    python3 scripts/locale_gaps.py list --lang hu --keys   # which, for one language
    python3 scripts/locale_gaps.py export work/            # work/<lang>.json per language
    python3 scripts/locale_gaps.py check work/ hu de       # is work/hu.json well-formed?
    python3 scripts/locale_gaps.py merge work/ hu de       # into media/locale/hu, de
    python3 scripts/locale_gaps.py dedupe                  # a key held twice: keep the later entry

A work list is one JSON object per language:

    {"UltraPress": {"<English key>": "<English text, or a plural object>", ...},
     "base/Text":  {...}}

Translate each value in place (keys stay character for character) and run
`check`, then `merge`. `merge` adds only entries the catalogue lacks; with
--replace it also overwrites the ones it has (a correction). A catalogue that
does not exist yet is created, marked "machine draft <date>, reviewed by -"
like the others until a person has read it.

What `check` holds a translation to (what check_locale_catalogues.py will
hold the catalogue to, and a little more): the placeholders of the source
({0}, {1}, {n}) are all there; a plural text is an object with the forms the
language's plural rule needs, each with {n}; a menu text that ends in "..."
still does; of a key written "context|Text" only the text is translated; no
value is empty or padded with blanks.

`dedupe` repairs what check_locale_catalogues.py reports as a duplicate key:
two branches that each add the same text to a catalogue can merge into a file
that holds it twice. The program reads the later entry, so that one stays;
where the two differ, both are printed for whoever wants to choose.

A regional variant (pt-BR) holds only what differs from its parent (pt): it
lacks an entry only where the parent lacks it too, and gets no work list of
its own unless --variants asks for one.

`check` and `merge` refuse a language whose catalogue holds a key twice,
naming both entries: writing the file would keep the later one and drop the
other without a word - in German, "Zeilensprung" under the English
"Interlaced". Remove one of the two, then merge again.

Who translates: scripts/translate_catalogue.py drafts through UltraAI where a
provider is configured. Without one, give each language's work list to a
translator - a person or a model - who first reads that language's existing
catalogues for its terms and form of address, and have a second reader go
over the result against the English before merging: a short text with two
meanings ("Place", "Feed", "Key") is where a first draft goes wrong.
"""
import argparse
import datetime
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_locale_catalogues import CATEGORIES, LOCALE, PLACEHOLDER, ROOT, base_language, entries_of  # noqa: E402


def load(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}


def keys_held_twice(path: Path) -> list:
    """(key, earlier value, later value) for each key a JSON object in the
    file holds twice, a plural entry's forms included. A parser keeps the
    later entry and says nothing, so a catalogue written back from its parsed
    form loses the earlier one."""
    found = []

    def pairs(items):
        seen = {}
        for key, value in items:
            if key in seen:
                found.append((key, seen[key], value))
            seen[key] = value
        return seen

    if path.exists():
        json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=pairs)
    return found


def set_names(locale: Path) -> list:
    """Every set of the English catalogues: "Standard", "UltraMail", "base/Text"."""
    en = locale / "en"
    names = [p.stem for p in sorted(en.glob("*.json"))]
    names += ["base/" + p.stem for p in sorted((en / "base").glob("*.json"))] if (en / "base").exists() else []
    return names


def languages(locale: Path) -> list:
    return [p.name for p in sorted(locale.iterdir()) if p.is_dir() and p.name != "en"]


def is_variant(locale: Path, lang: str) -> bool:
    """A regional variant has its parent language beside it: pt-BR beside pt.
    (zh-Hans and zh-Hant have no zh: they are languages of their own.)"""
    parts = lang.split("-")
    return any((locale / "-".join(parts[:depth])).is_dir() for depth in range(len(parts) - 1, 0, -1))


def below(locale: Path, name: str) -> list:
    """The sets a text of `name` is looked up in after `name` itself: an
    application's base sets in the order its English catalogue names them,
    then the standard set; for a base set the standard set alone."""
    if name == "Standard":
        return []
    if name.startswith("base/"):
        return ["Standard"]
    return ["base/" + base for base in load(locale / "en" / (name + ".json")).get("@bases", [])] + ["Standard"]


def have_keys(locale: Path, lang: str, name: str) -> set:
    """The keys `lang` can show a translation for when an application asks
    the set `name`: its own entries, those of the sets below it, and the
    same of its parent languages (pt-BR takes pt's) - the runtime's walk."""
    have = set()
    parts = lang.split("-")
    for depth in range(len(parts), 0, -1):
        folder = locale / "-".join(parts[:depth])
        for layer in [name] + below(locale, name):
            have |= set(entries_of(load(folder / (layer + ".json"))))
    return have


def gaps(locale: Path = LOCALE, langs=None, sets=None) -> dict:
    """{lang: {set name: {key: English value}}} - only what is missing."""
    result = {}
    for lang in langs or languages(locale):
        per_set = {}
        for name in sets or set_names(locale):
            source = entries_of(load(locale / "en" / (name + ".json")))
            have = have_keys(locale, lang, name)
            missing = {key: value for key, value in source.items() if key not in have}
            if missing:
                per_set[name] = missing
        result[lang] = per_set
    return result


def plural_forms(lang: str) -> list:
    return CATEGORIES.get(base_language(lang), ["one", "other"])


def check_value(lang: str, key: str, source, value) -> list:
    """What is wrong with `value` as the translation of `key`; [] when nothing."""
    problems = []
    src_text = source if isinstance(source, str) else " ".join(source.values())
    wanted = set(PLACEHOLDER.findall(src_text))
    if isinstance(source, dict):
        forms = plural_forms(lang)
        if isinstance(value, str):
            if forms != ["other"]:
                return ["is a plural text: it needs an object with the forms %s" % ", ".join(forms)]
            value = {"other": value}
        if not isinstance(value, dict):
            return ["is a plural text: it needs an object with the forms %s" % ", ".join(forms)]
        for form in forms:
            if form not in value:
                problems.append("lacks the plural form %r" % form)
        for form, text in value.items():
            if not isinstance(text, str) or not text.strip():
                problems.append("plural form %r is empty" % form)
            elif "{n}" in src_text and "{n}" not in text:
                problems.append("plural form %r has no {n}" % form)
        return problems
    if not isinstance(value, str) or not value.strip():
        return ["is empty"]
    have = set(PLACEHOLDER.findall(value))
    for p in sorted(wanted - have):
        problems.append("lost the placeholder {%s}" % p)
    for p in sorted(have - wanted):
        problems.append("has a placeholder {%s} the source does not" % p)
    if value != value.strip():
        problems.append("begins or ends with a blank")
    if source.endswith("...") and not (value.endswith("...") or value.endswith("…")):
        problems.append("must end with ... like the source")
    if "|" in key and value.startswith(key.split("|", 1)[0] + "|"):
        problems.append("repeats the context before |: translate the text after it only")
    if "\n" in value and "\n" not in source:
        problems.append("has a line break the source does not")
    return problems


def check_work(locale: Path, folder: Path, lang: str, replace: bool) -> tuple:
    """(problems, entries ready to merge as {set: {key: value}})."""
    path = folder / (lang + ".json")
    try:
        work = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as err:
        return ["%s: cannot be read: %s" % (path, err)], {}
    problems, ready = [], {}
    if not isinstance(work, dict):
        return ["%s: is not a JSON object" % path], {}
    known = set(set_names(locale))
    for name, entries in work.items():
        if name not in known:
            problems.append("%s: there is no English set of that name" % name)
            continue
        if not isinstance(entries, dict):
            problems.append("%s: is not an object of key: translation" % name)
            continue
        source = entries_of(load(locale / "en" / (name + ".json")))
        target = locale / lang / (name + ".json")
        have = entries_of(load(target))
        # Writing a catalogue that holds a key twice keeps the later entry
        # and drops the earlier one unseen: let a person choose first.
        for key, earlier, later in keys_held_twice(target):
            problems.append("%s: %r is in %s/%s.json twice, %s - merging would keep only the later one; "
                            "remove one of the two, then merge again"
                            % (name, key, lang, name, "with the same text" if earlier == later
                               else "as %s and as %s" % (json.dumps(earlier, ensure_ascii=False),
                                                         json.dumps(later, ensure_ascii=False))))
        for key, value in entries.items():
            if key not in source:
                problems.append("%s: %r is not a key of the English set (changed, or removed since the export)" % (name, key))
                continue
            for problem in check_value(lang, key, source[key], value):
                problems.append("%s: %r %s" % (name, key, problem))
            # Three words or more, unchanged: nobody translated it. (A name, a
            # unit or "HTML: {0}  {1}" is the same in any language.)
            if isinstance(value, str) and isinstance(source[key], str) and value == source[key] \
                    and len([w for w in PLACEHOLDER.sub(" ", value).split() if sum(c.isalpha() for c in w) > 1]) > 2:
                problems.append("%s: %r is still the English text" % (name, key))
            if key in have and not replace:
                continue
            ready.setdefault(name, {})[key] = value
    return problems, ready


def catalogue_order(path: Path, texts: dict) -> list:
    """The keys of `texts` in the order to write them to `path`: sorted
    without regard to case, as the extractor writes the English catalogues -
    unless the file is there and is not in that order (a standard catalogue
    that other tools appended to). Then its keys keep their places and each
    new one goes in after the key it sorts behind: sorting such a file whole
    would move a thousand lines to add seven, and every other branch that
    touches the file would have to merge around that."""
    try:
        old = [key for key in json.loads(path.read_text(encoding="utf-8")) if not key.startswith("@")]
    except (OSError, ValueError, AttributeError):
        old = []
    kept = [key for key in old if key in texts]
    if kept == sorted(kept, key=str.lower):
        return sorted(texts, key=str.lower)
    order = list(kept)
    for key in sorted(set(texts) - set(kept), key=str.lower):
        behind = [i for i, there in enumerate(order) if there.lower() <= key.lower()]
        # after the greatest key that sorts before it; the first place when none does
        at = max(behind, key=lambda i: (order[i].lower(), i)) + 1 if behind else 0
        order.insert(at, key)
    return order


def write_catalogue(path: Path, lang: str, data: dict):
    meta = {k: v for k, v in data.items() if k.startswith("@")}
    if "@language" not in meta:
        meta = {"@language": lang,
                "@translated-by": "machine draft %s, reviewed by -" % datetime.date.today().isoformat(), **meta}
    texts = entries_of(data)
    ordered = dict(meta)
    for key in catalogue_order(path, texts):
        ordered[key] = texts[key]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(ordered, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def cmd_list(args) -> int:
    found = gaps(args.locale, args.lang or None, args.set or None)
    if not args.variants and not args.lang:
        found = {lang: per_set for lang, per_set in found.items() if not is_variant(args.locale, lang)}
    by_set = {}
    for lang, per_set in found.items():
        for name, missing in per_set.items():
            by_set.setdefault(name, {})[lang] = missing
    total = 0
    for name in sorted(by_set):
        counts = {lang: len(missing) for lang, missing in by_set[name].items()}
        total += sum(counts.values())
        low, high = min(counts.values()), max(counts.values())
        spread = str(high) if low == high else "%d to %d" % (low, high)
        print("%s: %s text(s) missing in %d language(s)" % (name, spread, len(counts)))
        if args.keys:
            for lang in sorted(by_set[name]):
                for key in by_set[name][lang]:
                    print("  %s  %s" % (lang, json.dumps(key, ensure_ascii=False)))
    print("locale_gaps: %d missing entr%s in %d set(s)" % (total, "y" if total == 1 else "ies", len(by_set)))
    return 0


def cmd_export(args) -> int:
    langs = args.lang or [lang for lang in languages(args.locale) if args.variants or not is_variant(args.locale, lang)]
    found = gaps(args.locale, langs, args.set or None)
    args.folder.mkdir(parents=True, exist_ok=True)
    for lang in langs:
        per_set = found.get(lang, {})
        count = sum(len(missing) for missing in per_set.values())
        if not count:
            continue
        (args.folder / (lang + ".json")).write_text(
            json.dumps(per_set, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
        print("%s: %d text(s) in %d set(s)" % (lang, count, len(per_set)))
    return 0


def cmd_check(args) -> int:
    failed = 0
    for lang in args.lang:
        problems, ready = check_work(args.locale, args.folder, lang, args.replace)
        for problem in problems:
            print("%s: %s" % (lang, problem))
        failed += bool(problems)
        print("%s: %d entr%s ready, %d problem(s)" % (lang, sum(len(e) for e in ready.values()),
                                                     "y" if sum(len(e) for e in ready.values()) == 1 else "ies",
                                                     len(problems)))
    return 1 if failed else 0


def cmd_merge(args) -> int:
    failed = 0
    for lang in args.lang:
        problems, ready = check_work(args.locale, args.folder, lang, args.replace)
        if problems:
            for problem in problems:
                print("%s: %s" % (lang, problem))
            print("%s: not merged, %d problem(s)" % (lang, len(problems)))
            failed += 1
            continue
        added = 0
        for name, entries in ready.items():
            path = args.locale / lang / (name + ".json")
            data = load(path)
            data.update(entries)
            write_catalogue(path, lang, data)
            added += len(entries)
        print("%s: %d entr%s merged into %d set(s)" % (lang, added, "y" if added == 1 else "ies", len(ready)))
    return 1 if failed else 0


def cmd_dedupe(args) -> int:
    """Rewrite every catalogue that holds a key twice, keeping the later
    entry - the one the program already read - and say where the two
    differed, since that is a choice somebody may want to look at."""
    from check_locale_catalogues import duplicate_keys
    rewritten = 0
    for path in sorted(args.locale.rglob("*.json")):
        text = path.read_text(encoding="utf-8")
        try:
            twice = duplicate_keys(text)
        except ValueError:
            continue    # check_locale_catalogues.py reports a file that does not parse
        if not twice:
            continue
        for key, earlier, later in twice:
            print("%s: %r %s" % (path.relative_to(args.locale).as_posix(), key,
                                 "twice with the same text" if earlier == later
                                 else "kept %s, dropped %s" % (json.dumps(later, ensure_ascii=False),
                                                               json.dumps(earlier, ensure_ascii=False))))
        # as the file is, less the earlier entries: a parsed object keeps a
        # key's first place and its last value
        path.write_text(json.dumps(json.loads(text), ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        rewritten += 1
    print("locale_gaps: %d catalogue(s) rewritten" % rewritten)
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument("--locale", type=Path, default=LOCALE, help="the catalogues' folder (default: media/locale)")
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("list", help="how many entries each set lacks")
    p.add_argument("--lang", action="append", help="only this language (may repeat)")
    p.add_argument("--set", action="append", help="only this set, e.g. UltraMail or base/Text (may repeat)")
    p.add_argument("--keys", action="store_true", help="name every missing key")
    p.add_argument("--variants", action="store_true", help="count regional variants (pt-BR) as languages of their own")
    p.set_defaults(run=cmd_list)

    p = sub.add_parser("export", help="write a work list per language")
    p.add_argument("folder", type=Path)
    p.add_argument("--lang", action="append")
    p.add_argument("--set", action="append")
    p.add_argument("--variants", action="store_true")
    p.set_defaults(run=cmd_export)

    for name, run, text in (("check", cmd_check, "check a translated work list"),
                            ("merge", cmd_merge, "put a translated work list into the catalogues")):
        p = sub.add_parser(name, help=text)
        p.add_argument("folder", type=Path)
        p.add_argument("lang", nargs="+")
        p.add_argument("--replace", action="store_true", help="also overwrite entries the catalogue has")
        p.set_defaults(run=run)

    p = sub.add_parser("dedupe", help="remove the earlier of two entries with one key, in every catalogue")
    p.set_defaults(run=cmd_dedupe)

    args = parser.parse_args(argv)
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
