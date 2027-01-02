#!/usr/bin/env python3
"""Rewrite the English source catalogues from the Tr() sites in the sources.

Docs/UltraCanvas/UltraCanvasLocalisationProposal.md §8. Every call of
Tr("..."), TrC("ctx", "..."), TrN("one", "many", n), TrNC("ctx", "one", "many", n), TrF("...", ...) and TrBoth("...", ...)
with a literal is a key:

- the framework's (UltraCanvas/{include,core,dialogs,libspecific,OS,PixelFX,Plugins}),
  UltraCloud's (its shared dialogs and its failure messages) and
  UltraAI/ui's (speech to text and text recognition, for several programs),
  UltraAI/runtime's and UltraAI/adapters' (what they tell a person) go into
  media/locale/en/Standard.json, which is maintained as well as
  generated: a key the sources use is added, nothing is ever removed, so
  the curated vocabulary (the proposal's Appendix A) stays for the
  applications. So do the texts of a data file that a shared window shows
  through Tr(variable) (DATA_TEXTS: what UltraAI's model catalogue says of
  each model);
- an application's (Apps/<App>/) go into media/locale/en/<Name>.json,
  <Name> being the name it gives Initialize(); the file is rewritten from
  the sources, keeping its metadata ("@bases", "@source-language", ...),
  and a key the standard set or one of its base sets already has is listed
  under "@inherited" rather than repeated.

The base sets, media/locale/en/base/<Base>.json, are curated by hand and
never touched here.

    python3 scripts/extract_ui_strings.py            # rewrite the en catalogues
    python3 scripts/extract_ui_strings.py --check    # exit 1 when a rewrite would change one (CI)
    python3 scripts/extract_ui_strings.py --unused   # list the standard texts no source uses

A catalogue two branches both changed is never merged by hand: merge, and
run this. A catalogue the merge left conflicted (<<<<<<< markers, not JSON)
is read from what git keeps for it - the two sides (the index's stages 2
and 3) and their merge base (stage 1) - its hand-set metadata ("@bases",
...) from the sides, and for Standard.json the keys either side has, less
those one side removed since the base: a text retired on one branch stays
retired, where taking every key of both brought it back from the other.
Then it is written whole from the sources; `git add` it after. Metadata the
two sides set differently is not guessed: that is reported, and the
catalogue left as it is.

Since nothing here removes a key from Standard.json, a text the framework
stops using stays in it, translated in every language. --unused lists the
standard texts no Tr() site in the repository's sources uses (git ls-files:
the framework, UltraCloud, every application, the tests), in three groups:
left over - no source has the text at all and the proposal's vocabulary
(Appendix A.1) does not list it: the ones to retire, by removing the line
from en/Standard.json and from every translation's Standard.json
(check_locale_catalogues.py reports a translation that keeps one); in a
source as a plain literal - perhaps translated through a variable,
Tr(name), which no site names: look before retiring; and the vocabulary
Appendix A.1 keeps for the applications that none uses yet: they stay.
It writes nothing and exits 0.

A key is the literal as written, escapes decoded; a TrC key is
"context|text" with the text alone as its English value; a TrN key is the
singular, its entry the two forms; a TrF key keeps its {0} placeholders. Adjacent literals ("a" "b") are one.
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOCALE = ROOT / "media" / "locale"
# The framework, and the modules' shared dialogs every application that uses
# the module shows (UltraCloud's account and picker dialogs, and why a cloud
# call failed: UltraFiler, UltraPress): their texts are the standard set's.
# UltraCanvas/dialogs is the framework's too (the curves, image export, CSV,
# metadata and 3D model dialogs), and was left out until 2026-12: its texts
# were never catalogued, so nothing there was translated. The same for
# UltraCanvas/PixelFX (an image's metadata as text) until 2027-01, and for
# UltraAI/ui (speech to text, text recognition), UltraAI/runtime and
# UltraAI/adapters, which Texter, UltraClipboard and UltraAIApp share.
FRAMEWORK_DIRS = ["UltraCanvas/include", "UltraCanvas/core", "UltraCanvas/dialogs", "UltraCanvas/libspecific",
                  "UltraCanvas/OS", "UltraCanvas/PixelFX",
                  "UltraCanvas/Plugins", "UltraCloud", "UltraAI/ui",
                  "UltraAI/runtime", "UltraAI/adapters"]
SKIP_APPS = {"CSSLayoutTests"}
LIT = r'"((?:[^"\\\n]|\\.)*)"'
SITE = re.compile(r"(?<![A-Za-z0-9_:])(Tr|TrC|TrNC|TrN|TrF|TrBoth)\s*\(")
SOURCE_SUFFIXES = (".cpp", ".h", ".mm", ".hpp")


ESCAPE = re.compile(r"\\(u[0-9a-fA-F]{4}|U[0-9a-fA-F]{8}|x[0-9a-fA-F]{1,2}|[0-7]{1,3}|.)", re.S)
SIMPLE_ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "a": "\a", "b": "\b", "f": "\f", "v": "\v",
                  '"': '"', "'": "'", "\\": "\\", "?": "?"}


def unescape(s: str) -> str:
    """The text a C++ string literal's body stands for: \\n, \\", \\\\, \\xHH, octal,
    \\uXXXX and \\UXXXXXXXX (a character outside Latin-1, such as \\u2022, as
    the UTF-8 text the compiler emits).

    \\xHH and octal escapes are bytes, as in the compiled narrow literal: a
    source that spells a character as its UTF-8 bytes ("\\xC2\\xB7" for the
    middle dot) means that character, so the bytes are gathered and decoded
    as UTF-8 together. Only when they are not valid UTF-8 is each one read
    as a character of its own, as before."""
    if "\\" not in s:
        return s

    data = bytearray()
    pos = 0
    for m in ESCAPE.finditer(s):
        data += s[pos:m.start()].encode("utf-8")
        e = m.group(1)
        if e[0] == "x":
            data.append(int(e[1:], 16))
        elif e[0] in "01234567":
            data.append(int(e, 8) & 0xFF)
        elif e[0] in "uU":
            data += chr(int(e[1:], 16)).encode("utf-8")
        else:
            data += SIMPLE_ESCAPES.get(e, e).encode("utf-8")
        pos = m.end()
    data += s[pos:].encode("utf-8")
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        pass

    def one(m):
        e = m.group(1)
        if e[0] in "uUx":
            return chr(int(e[1:], 16))
        if e[0] in "01234567":
            return chr(int(e, 8))
        return SIMPLE_ESCAPES.get(e, e)

    return ESCAPE.sub(one, s)


def strip_comments(text: str) -> str:
    """The source without its // and /* */ comments. String and character
    literals are walked over, so a "/*" or "//" inside one (a comment
    opener in a list of markers, a URL) does not swallow the code after it;
    the newlines of a block comment stay, so line numbers hold."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            end = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, end))
            i = end
        else:
            out.append(c)
            i += 1
    return "".join(out)


def literal_args(text: str, open_paren: int):
    """The leading literal arguments of the call opening at open_paren:
    a list of decoded strings, stopping at the first non-literal argument."""
    i = open_paren + 1
    args = []
    current = None
    while i < len(text):
        c = text[i]
        if c.isspace():
            i += 1
            continue
        if c == '"':
            m = re.compile(LIT).match(text, i)
            if not m:
                break
            current = (current or "") + unescape(m.group(1))
            i = m.end()
            continue
        if c == ",":
            if current is None:
                break
            args.append(current)
            current = None
            i += 1
            continue
        if c == ")":
            if current is not None:
                args.append(current)
            break
        break   # anything else: a variable, an expression
    return args


def sites_in(path: Path):
    try:
        text = path.read_text(encoding="utf-8", errors="ignore")
    except OSError:
        return []
    text = strip_comments(text)
    found = []
    for m in SITE.finditer(text):
        name = m.group(1)
        args = literal_args(text, m.end() - 1)
        if name == "Tr" and len(args) >= 1:
            found.append(("entry", args[0], None))
        elif name in ("TrF", "TrBoth") and len(args) >= 1:
            found.append(("entry", args[0], None))
        elif name == "TrC" and len(args) >= 2:
            found.append(("context", args[0] + "|" + args[1], args[1]))
        elif name == "TrN" and len(args) >= 2:
            found.append(("plural", args[0], args[1]))
        elif name == "TrNC" and len(args) >= 3:
            found.append(("context-plural", args[0] + "|" + args[1], (args[1], args[2])))
    return found


# Texts that are data: (file, the list in it, the field of an entry), shown
# through Tr(variable), which no site names. The "Get a local model" window
# (UltraAI/ui) says what each model is good at in the catalogue's words; a
# model only a catalogue source names reads English there.
DATA_TEXTS = [("Server/UltraAIModelServer/ultraai_models/seed/catalogue.json", "models", "description")]


def data_texts():
    found = {}
    for name, entries, field in DATA_TEXTS:
        for entry in json.loads((ROOT / name).read_text(encoding="utf-8"))[entries]:
            if entry.get(field):
                found.setdefault(entry[field], entry[field])
    return found


def walk(folder: Path):
    for path in sorted(folder.rglob("*")):
        if path.suffix in SOURCE_SUFFIXES and path.is_file():
            yield path


def collect(folders):
    entries, plurals = {}, {}
    for folder in folders:
        for path in walk(folder):
            for kind, key, plural in sites_in(path):
                if kind == "entry":
                    entries.setdefault(key, key)
                elif kind == "context":
                    entries.setdefault(key, plural)        # "button|Open": "Open" - the text without its context
                elif kind == "context-plural":
                    plurals.setdefault(key, {"one": plural[0], "other": plural[1]})   # the forms without their context
                else:
                    plurals.setdefault(key, {"one": key, "other": plural})
    return entries, plurals


CONFLICT_MARKER = re.compile(r"^(<{7}|={7}|>{7})( |$)", re.M)


class MetadataConflict(Exception):
    """A catalogue the merge left conflicted whose two sides set its metadata differently."""


def merge_side(path: Path, stage: int) -> dict:
    """The catalogue as one side of an unfinished merge had it: stage 2 is
    the branch merged into, 3 the one merged in, 1 their merge base. {} when
    that stage has none (a file both sides added has no base)."""
    rel = path.relative_to(ROOT).as_posix()
    shown = subprocess.run(["git", "show", ":%d:%s" % (stage, rel)], cwd=ROOT, capture_output=True,
                           text=True, encoding="utf-8")
    if shown.returncode != 0:
        return {}
    try:
        return json.loads(shown.stdout)
    except ValueError:
        return {}


def merge_entries(base: dict, ours: dict, theirs: dict) -> dict:
    """The entries of a conflicted catalogue: every key either side has, less
    each key of the merge base one side no longer has - a text one branch
    retired stays retired, where taking every key of both sides brought it
    back from the other. Ours last, so its wording wins a key both have.
    Without a base (both sides added the file) every key of both."""
    merged = {}
    for side in (theirs, ours):
        merged.update({k: v for k, v in side.items() if not k.startswith("@")})
    for key in base:
        if not key.startswith("@") and (key not in ours or key not in theirs):
            merged.pop(key, None)
    return merged


def read_conflicted(path: Path) -> dict:
    """A catalogue the merge left with conflict markers, read from both
    sides and their merge base: the sides' metadata (the same on both, or
    one side's alone), and for the standard set the keys merge_entries
    keeps."""
    ours, theirs = merge_side(path, 2), merge_side(path, 3)
    if not ours and not theirs:
        raise MetadataConflict("conflict markers, and git has no sides for it (not in a merge?)")
    base = merge_side(path, 1)
    merged = {}
    for key in sorted({k for k in ours if k.startswith("@")} | {k for k in theirs if k.startswith("@")}):
        if key == "@inherited":
            continue                        # worked out again from the sources
        if key in ours and key in theirs and ours[key] != theirs[key]:
            raise MetadataConflict("%s differs between the two sides: %s / %s"
                                   % (key, json.dumps(ours[key]), json.dumps(theirs[key])))
        merged[key] = ours[key] if key in ours else theirs[key]
    merged.update(merge_entries(base, ours, theirs))
    print("%s: merge conflict - rebuilt from both sides, their base and the sources; git add it"
          % path.relative_to(ROOT), file=sys.stderr)
    return merged


def read_catalogue(path: Path):
    if not path.exists():
        return {}
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as err:
        print("%s: not read: %s" % (path.relative_to(ROOT), err), file=sys.stderr)
        return {}
    if CONFLICT_MARKER.search(text):
        return read_conflicted(path)
    try:
        return json.loads(text)
    except ValueError as err:
        print("%s: not read: %s" % (path.relative_to(ROOT), err), file=sys.stderr)
        return {}


def serialize(meta: dict, entries: dict, plurals: dict) -> str:
    out = {}
    for key in ("@language", "@name", "@source-language", "@translated-by", "@bases", "@inherited"):
        if key in meta and meta[key] not in ("", [], None):
            out[key] = meta[key]
    for key in sorted(set(entries) | set(plurals), key=lambda k: (k.lower(), k)):
        out[key] = plurals[key] if key in plurals else entries[key]
    return json.dumps(out, ensure_ascii=False, indent=2) + "\n"


def app_name(folder: Path) -> str:
    for path in walk(folder):
        # Initialize("Name"), or a helper that passes it on as its last
        # argument - DemoApp's InitializeSystem(g_app, "UltraCanvasDemo").
        m = re.search(r'Initialize\w*\((?:[^()"]*,\s*)?"([^"]+)"\)', path.read_text(encoding="utf-8", errors="ignore"))
        if m:
            return m.group(1)
    return folder.name


def keys_of(catalogue: dict):
    return {k for k in catalogue if not k.startswith("@")}


PROPOSAL = ROOT / "Docs" / "UltraCanvas" / "UltraCanvasLocalisationProposal.md"


def repository_sources():
    """Every source file git tracks (no build output, no scratch); every
    one under the folders the extractor reads when git is not at hand."""
    listed = subprocess.run(["git", "ls-files", "-z", "--"] + ["*" + s for s in SOURCE_SUFFIXES],
                            cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    if listed.returncode == 0 and listed.stdout:
        return [ROOT / name for name in listed.stdout.split("\0") if name]
    folders = [ROOT / d for d in FRAMEWORK_DIRS] + [ROOT / "Apps"]
    return [path for folder in folders if folder.exists() for path in walk(folder)]


def curated_vocabulary(proposal_text: str) -> str:
    """Appendix A.1 of the localisation proposal - the vocabulary the
    standard set keeps for the applications, written as comma-separated
    items under bold headings ("**Actions.** New... 2, Open 9 `fw`, ...") -
    as one line, each heading a comma; "" when the section is not found."""
    start = proposal_text.find("### A.1")
    end = proposal_text.find("### A.2", start + 1)
    if start < 0:
        return ""
    section = proposal_text[start:end if end > start else len(proposal_text)]
    return " ".join(re.sub(r"\*\*[^*]+\*\*", ",", section).split())


# An item of the vocabulary starts after a comma (or a heading, which is
# one) or inside backticks (`month|May`), and ends where its text does: at a
# comma or full stop, an ellipsis ("Loading..."), its plural ("{n} hour /
# hours"), its count ("Find 3") or its `fw` mark.
VOCABULARY_ITEM = r"(?:^|,\s*|`)%s(?=$|[,.;`\u2026]| /| \d| `)"


def in_vocabulary(key: str, vocabulary: str) -> bool:
    """Whether the vocabulary has the key as an item of its own: as
    written, as its text without a TrC context, or without a trailing
    ellipsis. "Find" is not "Find Next"'s, nor "Units" a heading's."""
    text = key.split("|", 1)[1] if "|" in key[1:] else key
    for form in {key, text, text.rstrip(".\u2026").rstrip()}:
        if form and re.search(VOCABULARY_ITEM % re.escape(form), vocabulary):
            return True
    return False


def unused_standard_texts(standard: dict, sources, vocabulary: str):
    """The standard set's keys no Tr() site in the sources uses, in three
    groups: (left over, [(key, a file with the text as a plain literal)],
    the vocabulary's)."""
    used, literals = set(data_texts()), {}
    literal = re.compile(LIT)
    for path in sources:
        for _, key, _ in sites_in(path):
            used.add(key)
        try:
            text = strip_comments(path.read_text(encoding="utf-8", errors="ignore"))
        except OSError:
            continue
        for m in literal.finditer(text):
            literals.setdefault(unescape(m.group(1)), path)
    left_over, as_literal, kept = [], [], []
    for key in sorted(keys_of(standard) - used, key=lambda k: (k.lower(), k)):
        text = key.split("|", 1)[1] if "|" in key[1:] else key
        if in_vocabulary(key, vocabulary):
            kept.append(key)
        elif text in literals:
            as_literal.append((key, literals[text]))
        else:
            left_over.append(key)
    return left_over, as_literal, kept


def report_unused(standard_path: Path) -> int:
    standard = read_catalogue(standard_path)
    try:
        vocabulary = curated_vocabulary(PROPOSAL.read_text(encoding="utf-8"))
    except OSError:
        vocabulary = ""
    left_over, as_literal, kept = unused_standard_texts(standard, repository_sources(), vocabulary)
    rel = standard_path.relative_to(ROOT)
    print("extract_ui_strings --unused: %d of %d text(s) in %s have no Tr() site in the sources"
          % (len(left_over) + len(as_literal) + len(kept), len(keys_of(standard)), rel))
    print("\nLeft over - no source has the text, and the vocabulary (Appendix A.1) does not list it.")
    print("Retire one by removing its line from %s and from every translation's Standard.json" % rel)
    print("(check_locale_catalogues.py reports a translation that keeps it): %d" % len(left_over))
    for key in left_over:
        print("  " + json.dumps(key, ensure_ascii=False))
    print("\nIn a source as a plain literal - perhaps translated through a variable; look before retiring: %d"
          % len(as_literal))
    for key, path in as_literal:
        print("  %s  (%s)" % (json.dumps(key, ensure_ascii=False), path.relative_to(ROOT).as_posix()))
    print("\nThe vocabulary Appendix A.1 keeps for the applications, not used yet - stays: %d" % len(kept))
    for key in kept:
        print("  " + json.dumps(key, ensure_ascii=False))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument("--check", action="store_true", help="exit 1 when a catalogue would change; write nothing")
    parser.add_argument("--unused", action="store_true",
                        help="list the standard texts no Tr() site uses, grouped; write nothing")
    args = parser.parse_args()
    if args.unused:
        return report_unused(LOCALE / "en" / "Standard.json")
    changed = []
    unresolved = []                         # conflicted catalogues whose metadata the sides disagree on

    # The standard set: add, never remove
    standard_path = LOCALE / "en" / "Standard.json"
    try:
        standard = read_catalogue(standard_path)
    except MetadataConflict as err:
        print("%s: %s - merge its metadata by hand, then run this again"
              % (standard_path.relative_to(ROOT), err), file=sys.stderr)
        return 1
    meta = {k: v for k, v in standard.items() if k.startswith("@")}
    meta.setdefault("@language", "en")
    meta.setdefault("@name", "English")
    entries = {k: v for k, v in standard.items() if not k.startswith("@") and isinstance(v, str)}
    plurals = {k: v for k, v in standard.items() if not k.startswith("@") and isinstance(v, dict)}
    found_entries, found_plurals = collect([ROOT / d for d in FRAMEWORK_DIRS])
    found_entries.update(data_texts())
    for key, value in found_entries.items():
        if key not in entries and key not in plurals:
            entries[key] = value
    for key, forms in found_plurals.items():
        if key not in plurals:
            entries.pop(key, None)
            plurals[key] = forms
    text = serialize(meta, entries, plurals)
    if not standard_path.exists() or standard_path.read_text(encoding="utf-8") != text:
        changed.append(standard_path)
        if not args.check:
            standard_path.parent.mkdir(parents=True, exist_ok=True)
            standard_path.write_text(text, encoding="utf-8")
    standard_keys = set(entries) | set(plurals)

    # The base sets, for what an application inherits
    base_keys = {}
    for path in sorted((LOCALE / "en" / "base").glob("*.json")) if (LOCALE / "en" / "base").exists() else []:
        base_keys[path.stem] = keys_of(read_catalogue(path))

    # Each application: rewrite from the sources
    for folder in sorted((ROOT / "Apps").iterdir()):
        if not folder.is_dir() or folder.name in SKIP_APPS:
            continue
        found_entries, found_plurals = collect([folder])
        name = app_name(folder)
        path = LOCALE / "en" / (name + ".json")
        if not found_entries and not found_plurals and not path.exists():
            continue
        try:
            existing = read_catalogue(path)
        except MetadataConflict as err:
            unresolved.append("%s: %s" % (path.relative_to(ROOT), err))
            continue
        meta = {k: v for k, v in existing.items() if k.startswith("@")}
        meta.setdefault("@language", "en")
        inherited_from = set(standard_keys)
        for base in meta.get("@bases", []):
            inherited_from |= base_keys.get(base, set())
        entries = {k: v for k, v in found_entries.items() if k not in inherited_from}
        plurals = {k: v for k, v in found_plurals.items() if k not in inherited_from}
        inherited = sorted((set(found_entries) | set(found_plurals)) & inherited_from, key=lambda k: (k.lower(), k))
        meta["@inherited"] = inherited
        text = serialize(meta, entries, plurals)
        if not path.exists() or path.read_text(encoding="utf-8") != text:
            changed.append(path)
            if not args.check:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text, encoding="utf-8")

    for path in changed:
        print(("would rewrite " if args.check else "rewrote ") + str(path.relative_to(ROOT)))
    if unresolved:
        for line in unresolved:
            print(line + " - merge its metadata by hand, then run this again", file=sys.stderr)
        return 1
    if args.check and changed:
        print("extract_ui_strings: %d catalogue(s) out of date - run python3 scripts/extract_ui_strings.py" % len(changed))
        return 1
    print("extract_ui_strings: %s" % ("in sync" if args.check else "%d catalogue(s) rewritten" % len(changed)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
