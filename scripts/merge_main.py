#!/usr/bin/env python3
"""Take main into this branch, and resolve what a rule can resolve.

A pull request that main overtakes needs main merged in before GitHub will
merge it - and on a busy day that happens again an hour later. Most of what
then conflicts is not a disagreement between two changes at all, only two
changes written into the same place:

  * the header history - both branches put a `// Version: x.y.z - ...` line
    at the top of one file's history (and often a `// Last Modified:` date).
    Since the histories are kept in FileHistory/ (scripts/file_history.py)
    that is a branch from before: what it wrote becomes a pending note there;
  * a translated catalogue (media/locale/<language>/...json) - both added
    keys that sort next to each other;
  * an English catalogue (media/locale/en/*.json) - rebuilt from the sources,
    never merged;
  * a generated file (llms.txt, llms-full.txt, the wiki's element reference) -
    written on main after the merge, never carried by a branch.

#1519 met the first three within eight hours, each time by hand and each time
for a whole CI run. This does them by rule:

    python3 scripts/merge_main.py                  # merge origin/main, resolve, leave it staged
    python3 scripts/merge_main.py -m "Merge main into the <purpose> branch, and take <what>"
    python3 scripts/merge_main.py                  # again, after resolving the rest by hand

It starts `git merge --no-commit --no-ff origin/main` (or goes on with a merge
already in progress) and then, for every conflicted file:

  * generated file - main's copy is taken;
  * header history - both sides' new Version entries are kept, this branch's
    on top (it merges second, so its entries are the newest). Where its
    numbers are not above main's newest - both used 1.5.0, or main went on to
    1.14.0 - its entries are renumbered by replaying their steps (a patch, a
    minor, a major step) on top of main's newest, and every renumbering is
    printed: a doc or a test that names the old number has to follow. The
    later of two `Last Modified` dates is kept. The rest of the file is then
    merged by git as before; if that still conflicts, the file is left with
    only those conflicts in it;
  * the version in a Python package's pyproject.toml, raised by both - this
    branch's when it is above main's. When it is not, a person gives it the
    next number, because the documents that name it have to follow; the same
    number on both sides, which git does not see as a conflict, is named;
  * English catalogue - scripts/extract_ui_strings.py rebuilds it, once no
    source file is conflicted any more;
  * translated catalogue - merged key by key from the three versions (a key
    one side added, changed or removed is added, changed or removed; a key
    both sides changed differently is a real conflict), in the order of the
    English catalogue.

And two things git merges without any conflict:

  * a catalogue that now holds a key twice, because both sides added the same
    text and the two lines did not land next to each other. The earlier entry
    is removed (the program reads the later one) and the file staged;
    check_locale_catalogues.py would fail the pull request for it otherwise;
  * Django migrations both sides added to one application (the server's
    <app>/migrations/0003_*.py): two files with two names, both after the same
    migration, and Django runs neither ("Conflicting migrations detected").
    This branch's are renumbered to follow main's newest, point at it, and
    every mention of their old names follows. Main's stay as they are: a
    server may have run them. That is done after a merge that is already
    committed too - there, run this once more.

And before it calls the merge done - or commits it with -m - it asks
scripts/check_merge_drops.py what the staged merge leaves out of the build
files: a line one side added to CMakeLists.txt or a *.cmake file that is in
none of them now. That is the resolution that takes the side which moved a
block into a file of its own and so loses what main added to the block where
it was (#1504 nearly lost ULTRACANVAS_HAS_NATIVE_USER_FONTS) - git calls it an
ordinary conflict, and nothing fails at compile time. Such a merge is not
committed: put the lines back, or name each in the commit message
("Dropped on purpose: <line> - <why>") and commit it yourself.

Everything else - two changes to the same lines of code, a hand-curated base
set under media/locale/en/base/ - is a real conflict and stays as git left it,
listed at the end. Exit code 0 when nothing is left conflicted (the merge is
staged; commit it with a subject of your own, or pass -m), 1 when something
is, 2 when it could not start (uncommitted changes, no such base).

Nothing is committed without -m and nothing is pushed. Build and run the
checks before pushing, as after any merge. Standard library only.
"""

import argparse
import importlib.util
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

# A comment's opening, as the headers of this repository write them: C++,
# shell / Python / CMake, a block comment's inner lines, Lua / SQL, ini.
COMMENT = r"(?://|#|\*|--|;)"
VERSION = re.compile(rf"^(\s*{COMMENT}\s*Version:\s*)(\d+(?:\.\d+)*)(.*)$", re.DOTALL)
# A header field starts a new entry or ends the history; a continuation line
# is a comment line indented under its entry's text.
FIELD = re.compile(rf"^\s*{COMMENT}\s?(?:Version|Last Modified|Author|Copyright|License)\s*:")
CONTINUATION = re.compile(rf"^\s*{COMMENT}\s{{2,}}\S")
LAST_MODIFIED = re.compile(rf"^(\s*{COMMENT}\s*Last Modified:\s*)(\d{{4}}-\d{{2}}-\d{{2}})(.*)$",
                           re.DOTALL)
# The history sits in a file's head; a `Version:` further down is something else.
HEAD_LINES = 400

GENERATED = {"llms.txt", "llms-full.txt"}
# (the same files scripts/check_pr_overlap.py reports as "generated")
GENERATED_WIKI = re.compile(
    r"^Docs/Wiki/(?:(?:Elements|Groups)/[^/]+\.md|Element-Index\.md|Callback-Index\.md|_Sidebar\.md)$")
ENGLISH_CATALOGUE = re.compile(r"^media/locale/en/[^/]+\.json$")
TRANSLATED_CATALOGUE = re.compile(r"^media/locale/(?!en/)([^/]+)/((?:base/)?[^/]+\.json)$")
CATALOGUE = re.compile(r"^media/locale/")
MIGRATION = re.compile(r"^((?:.*/)?([^/]+)/migrations)/(\d{4}_\w+)\.py$")   # folder, application, name
PACKAGE_VERSION = re.compile(r'^(version\s*=\s*")(\d+(?:\.\d+)*)(")', re.MULTILINE)
MARKER = re.compile(r"^(?:<<<<<<<|>>>>>>>)(?: |$)", re.MULTILINE)


def git(*args, check=True, text=True):
    r = subprocess.run(["git", *args], capture_output=True, text=text)
    if check and r.returncode != 0:
        err = r.stderr if text else r.stderr.decode("utf-8", "replace")
        sys.exit(f"merge_main: git {' '.join(args)} failed: {err.strip()}")
    return r


def is_generated(path):
    return path in GENERATED or bool(GENERATED_WIKI.match(path))


# ---------------------------------------------------------------- history ---

def history(lines):
    """(first line, line after the last, entries) of the header history in
    `lines`, or None. An entry is its Version line and the continuation lines
    under it, as a tuple of lines."""
    start = None
    for i, line in enumerate(lines[:HEAD_LINES]):
        if VERSION.match(line):
            start = i
            break
    if start is None:
        return None
    entries, i = [], start
    while i < len(lines) and VERSION.match(lines[i]):
        j = i + 1
        while j < len(lines) and CONTINUATION.match(lines[j]) and not FIELD.match(lines[j]):
            j += 1
        entries.append(tuple(lines[i:j]))
        i = j
    return start, i, entries


def version_of(entry):
    m = VERSION.match(entry[0])
    return [int(part) for part in m.group(2).split(".")]


def with_version(entry, version):
    m = VERSION.match(entry[0])
    first = m.group(1) + ".".join(str(part) for part in version) + m.group(3)
    return (first,) + tuple(entry[1:])


def _padded(version, length):
    return list(version) + [0] * (length - len(version))


def _newer(a, b):
    n = max(len(a), len(b))
    return _padded(a, n) > _padded(b, n)


def replay(ours_new, base_top, theirs_top):
    """This branch's new entries (newest first) numbered so that they follow
    `theirs_top`: unchanged when they already do, else each step they took
    from `base_top` on (patch, minor, major) taken again from `theirs_top`.
    Returns (entries, [(old, new), ...])."""
    if not ours_new:
        return list(ours_new), []
    versions = [version_of(e) for e in ours_new]
    if _newer(versions[-1], theirs_top):
        return list(ours_new), []
    out, renamed = [], []
    before_old, before_new = list(base_top), list(theirs_top)
    for entry, old in zip(reversed(ours_new), reversed(versions)):
        n = max(len(old), len(before_old))
        a, b = _padded(old, n), _padded(before_old, n)
        step = next((i for i in range(n) if a[i] != b[i]), n - 1)
        if a < b:           # a history out of order: count it as the smallest step
            step = n - 1
        new = _padded(before_new, max(len(before_new), len(old), step + 1))
        new[step] += 1
        for i in range(step + 1, len(new)):
            new[i] = 0
        out.append(with_version(entry, new))
        if new != old:
            renamed.append((".".join(map(str, old)), ".".join(map(str, new))))
        before_old, before_new = old, new
    out.reverse()
    return out, renamed


def _last_modified(lines):
    for i, line in enumerate(lines[:HEAD_LINES]):
        m = LAST_MODIFIED.match(line)
        if m:
            return i, m
    return None


def merge_file(ours, base, theirs):
    """git's own three-way merge of three texts: (merged text, conflicts)."""
    with tempfile.TemporaryDirectory() as folder:
        paths = []
        for name, content in (("ours", ours), ("base", base), ("theirs", theirs)):
            path = os.path.join(folder, name)
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(content)
            paths.append(path)
        r = subprocess.run(["git", "merge-file", "-p", "-L", "HEAD", "-L", "base", "-L", "main",
                            *paths], capture_output=True)
    if r.returncode < 0 or r.returncode > 127:
        return None, -1
    return r.stdout.decode("utf-8"), r.returncode


def merge_history(base, ours, theirs):
    """Merge three versions of a source file whose header history both sides
    added to. Returns (text, conflicts left, [(old, new), ...]) - or None when
    the file has no such history, or a side changed more of it than adding
    entries on top (then it is not this rule's to decide)."""
    lines = {name: text.splitlines(keepends=True)
             for name, text in (("base", base), ("ours", ours), ("theirs", theirs))}
    found = {name: history(lines[name]) for name in lines}
    if any(found[name] is None for name in found):
        return None
    base_entries = found["base"][2]
    fresh = {}
    for name in ("ours", "theirs"):
        entries = found[name][2]
        if len(entries) < len(base_entries) or \
                entries[len(entries) - len(base_entries):] != base_entries:
            return None
        fresh[name] = entries[:len(entries) - len(base_entries)]
    if not fresh["ours"] and not fresh["theirs"]:
        merged_new, renamed = [], []
    else:
        base_top = version_of(base_entries[0]) if base_entries else [0]
        theirs_top = version_of(fresh["theirs"][0]) if fresh["theirs"] else base_top
        ours_new, renamed = replay(fresh["ours"], base_top, theirs_top)
        merged_new = ours_new + fresh["theirs"]
    block = [line for entry in merged_new + base_entries for line in entry]

    # The later of the two dates, written into all three so that it no
    # longer differs anywhere.
    dated = {name: _last_modified(lines[name]) for name in lines}
    stamp = None
    if dated["ours"] and dated["theirs"]:
        newest = max((dated["ours"], dated["theirs"]), key=lambda found_: found_[1].group(2))[1]
        stamp = newest.group(1) + newest.group(2) + newest.group(3)

    same = {}
    for name in lines:
        text_lines = list(lines[name])
        if stamp and dated[name]:
            text_lines[dated[name][0]] = stamp
        start, end, _ = found[name]
        same[name] = "".join(text_lines[:start] + block + text_lines[end:])
    merged, conflicts = merge_file(same["ours"], same["base"], same["theirs"])
    if merged is None:
        return None
    return merged, conflicts, renamed


def file_history():
    """scripts/file_history.py: the histories kept beside the sources."""
    global _file_history
    if _file_history is None:
        spec = importlib.util.spec_from_file_location("file_history", os.path.join(HERE, "file_history.py"))
        _file_history = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(_file_history)
    return _file_history


_file_history = None


def merge_moved_history(path, base, ours, theirs):
    """Merge a source file whose header history one side has moved to
    FileHistory/ (scripts/file_history.py) while the other still wrote into
    it. Returns (text, conflicts left, this branch's new notes, oldest first)
    - or None when no side moved it."""
    split = file_history().split_head
    was, mine, mains = (split(path, text) for text in (base, ours, theirs))
    had = bool(was[1] or was[2])
    if not had or (mine[1] or mine[2]) and (mains[1] or mains[2]):
        return None
    known = {note for _number, note in was[1]}
    fresh = [note for _number, note in reversed(mine[1]) if note and note not in known]
    merged, conflicts = merge_file(mine[0], was[0], mains[0])
    return None if merged is None else (merged, conflicts, fresh)


def move_new_heads(report):
    """A file this branch added, or git merged without a conflict, can still
    carry Version lines in its head: moved to the branch's pending notes."""
    if not os.path.exists("FileHistory/README.md"):
        return
    module = file_history()
    base = git("merge-base", "HEAD", "MERGE_HEAD", check=False).stdout.strip()
    if not base:
        return
    left = set(conflicted_files())
    paths = [p for p in git("diff", "--name-only", "--diff-filter=d", base, "HEAD").stdout.splitlines()
             if p not in left]
    name = module.branch_file()
    taken = module.take(paths, name)
    if taken:
        git("add", "--", *taken, *([name] if os.path.exists(name) else []))
        report.append(f"  {len(taken)} head(s) of this branch's files: their Version lines are now "
                      f"notes in {name}")


# -------------------------------------------------------------- catalogues ---

_MISSING = object()


def merge_catalogue(base, ours, theirs, english=None):
    """Three-way merge of a catalogue's keys. Returns (merged, keys both
    sides changed differently). `english` gives the order of the keys."""
    base = base or {}
    merged, conflicts = {}, []
    order = list(theirs)
    for position, key in enumerate(ours):       # a key of ours alone goes after its neighbour
        if key not in theirs:
            before = next((k for k in reversed(list(ours)[:position]) if k in order), None)
            order.insert(order.index(before) + 1 if before is not None else 0, key)
    for key in order:
        b = base.get(key, _MISSING)
        o = ours.get(key, _MISSING)
        t = theirs.get(key, _MISSING)
        if o == t or (o is _MISSING and t is _MISSING):
            value = o
        elif o == b or (o is _MISSING and b is _MISSING):
            value = t
        elif t == b or (t is _MISSING and b is _MISSING):
            value = o
        else:
            conflicts.append(key)
            value = t
        if value is not _MISSING:
            merged[key] = value

    meta = [k for k in merged if k.startswith("@")]
    rest = [k for k in merged if not k.startswith("@")]
    if english:
        index = {k: i for i, k in enumerate(k for k in english if not k.startswith("@"))}
        theirs_known = [index[k] for k in theirs if k in index]
        if theirs_known == sorted(theirs_known):    # main's file is in English order: keep it so
            place, last = {}, -1
            for key in rest:                        # a key English lacks stays behind its neighbour
                if key in index:
                    last = index[key]
                    place[key] = (last, 0)
                else:
                    place[key] = (last, 1)
            rest.sort(key=lambda k: place[k])
    return {k: merged[k] for k in meta + rest}, conflicts


def dump_catalogue(catalogue):
    return json.dumps(catalogue, ensure_ascii=False, indent=2) + "\n"


# ------------------------------------------------------------------- merge ---

def stage(number, path):
    """The file's base (1), ours (2) or theirs (3) version in a merge, or None."""
    r = git("show", f":{number}:{path}", check=False, text=False)
    if r.returncode != 0:
        return None
    try:
        return r.stdout.decode("utf-8")
    except UnicodeDecodeError:
        return None


def conflicted_files():
    return [p for p in git("diff", "--name-only", "--diff-filter=U").stdout.splitlines() if p]


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(text)


def take_theirs(path):
    if stage(3, path) is None:
        git("rm", "-q", "--", path, check=False)
    else:
        git("checkout", "--theirs", "--", path)
        git("add", "--", path)


def resolve_source(path, report):
    base, ours, theirs = stage(1, path), stage(2, path), stage(3, path)
    if base is None or ours is None or theirs is None:
        return False
    moved = merge_moved_history(path, base, ours, theirs)
    if moved is not None:
        merged, conflicts, fresh = moved
        module = file_history()
        for note in fresh:
            module.add_pending(module.branch_file(), [path], note)
        if fresh:
            git("add", "--", module.branch_file())
            report.append(f"  {path}: what this branch wrote into its head is now in "
                          f"{module.branch_file()}")
        write(path, merged)
        if conflicts == 0:
            git("add", "--", path)
            return True
        report.append(f"  {path}: the header history is out of it, {conflicts} conflict(s) "
                      f"in the code are left")
        return False
    result = merge_history(base, ours, theirs)
    if result is None:
        return False
    merged, conflicts, renamed = result
    for old, new in renamed:
        report.append(f"  {path}: this branch's Version {old} is now {new} "
                      f"(main's history went past it)")
    if conflicts == 0:
        write(path, merged)
        git("add", "--", path)
        return True
    try:
        with open(path, encoding="utf-8") as handle:
            before = len(MARKER.findall(handle.read())) // 2
    except (OSError, UnicodeDecodeError):
        before = conflicts + 1
    if conflicts < before:      # the history is settled; what is left is a real conflict
        write(path, merged)
        report.append(f"  {path}: the header history is merged, {conflicts} conflict(s) "
                      f"in the code are left")
    return False


def resolve_translated(path, report):
    m = TRANSLATED_CATALOGUE.match(path)
    ours, theirs = stage(2, path), stage(3, path)
    if ours is None or theirs is None:
        return False
    base = stage(1, path)
    english = None
    english_path = f"media/locale/en/{m.group(2)}"
    if os.path.exists(english_path):
        try:
            with open(english_path, encoding="utf-8") as handle:
                english = json.load(handle)
        except (OSError, ValueError):
            english = None          # unreadable: the keys keep main's order
    try:
        merged, conflicts = merge_catalogue(json.loads(base) if base else {},
                                            json.loads(ours), json.loads(theirs), english)
    except ValueError:
        return False
    if conflicts:
        shown = ", ".join(repr(k) for k in conflicts[:3])
        report.append(f"  {path}: both sides changed {shown}"
                      + (f" and {len(conflicts) - 3} more" if len(conflicts) > 3 else ""))
        return False
    write(path, dump_catalogue(merged))
    git("add", "--", path)
    return True


def package_version(text):
    """A pyproject.toml's `version = "x.y.z"` line as (match, numbers), or None."""
    m = PACKAGE_VERSION.search(text)
    return (m, [int(part) for part in m.group(2).split(".")]) if m else None


def merge_package(base, ours, theirs):
    """A Python package's pyproject.toml whose version both sides raised:
    (text, conflicts left) with this branch's when it is above main's - or
    None: the same or a lower one needs a new number, in the documents that
    name it as well."""
    was, mine, mains = package_version(base), package_version(ours), package_version(theirs)
    if not (was and mine and mains) or not mine[1] > mains[1] > was[1]:
        return None
    line = mine[0].group(0)
    level = [text[:found[0].start()] + line + text[found[0].end():]
             for text, found in ((ours, mine), (base, was), (theirs, mains))]
    merged, conflicts = merge_file(*level)
    return None if merged is None else (merged, conflicts)


def resolve_package(path, report):
    base, ours, theirs = stage(1, path), stage(2, path), stage(3, path)
    if os.path.basename(path) != "pyproject.toml" or None in (base, ours, theirs):
        return False
    result = merge_package(base, ours, theirs)
    if result is None or result[1]:
        return False
    write(path, result[0])
    git("add", "--", path)
    report.append(f"  {path}: this branch's version stays, it is above main's")
    return True


def same_package_versions():
    """The packages both sides of the merge in progress raised to one and the
    same version - which git merges without a word. Returns the notes."""
    base = git("merge-base", "HEAD", "MERGE_HEAD", check=False).stdout.strip()
    notes = []
    for path in git("ls-files", "--", "*pyproject.toml").stdout.splitlines():
        found = []
        for ref in (base, "HEAD", "MERGE_HEAD"):
            r = git("show", f"{ref}:{path}", check=False)
            found.append(package_version(r.stdout) if r.returncode == 0 else None)
        if None not in found and found[1][1] == found[2][1] != found[0][1]:
            notes.append(f"  {path}: both sides are {found[1][0].group(2)} - give this branch's work the next number, "
                         "in the documents that name it too")
    return notes


def rebuild_english(paths, report):
    script = os.path.join(HERE, "extract_ui_strings.py")
    r = subprocess.run([sys.executable, script], capture_output=True, text=True)
    if r.returncode != 0:
        report.append("  scripts/extract_ui_strings.py failed: "
                      + (r.stderr.strip().splitlines() or ["no message"])[-1])
        return []
    done = []
    for path in paths:
        try:
            with open(path, encoding="utf-8") as handle:
                json.load(handle)
        except (OSError, ValueError):
            continue
        git("add", "--", path)
        done.append(path)
    return done


def resolve_all():
    """Resolve the conflicted files of the merge in progress. Returns
    (resolved by kind, files left, notes)."""
    resolved = {"generated": [], "history": [], "english": [], "translated": []}
    notes = []
    for path in conflicted_files():
        if is_generated(path):
            take_theirs(path)
            resolved["generated"].append(path)
        elif not CATALOGUE.match(path) and resolve_source(path, notes):
            resolved["history"].append(path)
        else:
            resolve_package(path, notes)

    left = conflicted_files()
    english = [p for p in left if ENGLISH_CATALOGUE.match(p)]
    sources_left = [p for p in left if not CATALOGUE.match(p)]
    if english and sources_left:
        notes.append(f"  {len(english)} English catalogue(s) wait for the source files: "
                     "resolve those, then run this again")
    elif english:
        resolved["english"] = rebuild_english(english, notes)

    # A translated catalogue takes its order from the English one: it waits
    # while that is still conflicted.
    waiting = {p for p in conflicted_files() if ENGLISH_CATALOGUE.match(p)}
    for path in conflicted_files():
        m = TRANSLATED_CATALOGUE.match(path)
        if not m or f"media/locale/en/{m.group(2)}" in waiting:
            continue
        if resolve_translated(path, notes):
            resolved["translated"].append(path)
    return resolved, conflicted_files(), notes


def without_duplicates(text):
    """A catalogue's text with the earlier of two entries for one key
    removed, and the pairs found: (text, [(key, earlier, later)]). The same
    text and [] when no key is held twice or it is not JSON. git merges two
    branches that each added one text to an unsorted catalogue into a file
    with both lines and no conflict; a parser - and the program - keeps the
    later entry, so that is the one kept here."""
    found = []

    def pairs(items):
        seen = {}
        for key, value in items:
            if key in seen:
                found.append((key, seen[key], value))
            seen[key] = value
        return seen

    try:
        data = json.loads(text, object_pairs_hook=pairs)
    except ValueError:
        return text, []
    if not found:
        return text, []
    return json.dumps(data, ensure_ascii=False, indent=2) + "\n", found


def dedupe_catalogues():
    """Rewrite and stage every catalogue the merge left with a key twice.
    Returns the notes to print."""
    notes = []
    listed = git("ls-files", "--", "media/locale", check=False).stdout.splitlines()
    for path in listed:
        if not path.endswith(".json") or not os.path.isfile(path):
            continue
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        if "<<<<<<<" in text:
            continue
        fixed, twice = without_duplicates(text)
        if not twice:
            continue
        write(path, fixed)
        git("add", "--", path)
        differed = [key for key, earlier, later in twice if earlier != later]
        notes.append(f"  {path}: {len(twice)} key(s) were in it twice after the merge - the later entry kept"
                     + (f"; the two texts differed for {', '.join(repr(k) for k in differed[:3])}" if differed else ""))
    return notes


# -------------------------------------------------------------- migrations ---

def migrations_in(paths):
    """The Django migrations among the paths: {folder: (application, {names})}."""
    found = {}
    for path in paths:
        m = MIGRATION.match(path)
        if m:
            found.setdefault(m.group(1), (m.group(2), set()))[1].add(m.group(3))
    return found


def _named(app, name):
    """How Python names a migration: "shops", "0003_products"."""
    return re.compile(rf"""((["']){re.escape(app)}\2\s*,\s*(["']))({name})(?=\3)""")


def follows(app, text):
    """The migrations of its own application a migration names."""
    return {m.group(4) for m in _named(app, r"\d{4}_\w+").finditer(text)}


def renumber(app, mains, ours):
    """This branch's migrations of one application put after main's. Both are
    {name: text}. Returns ({old name: (new name, new text)}, problem): what
    has to change - nothing when they follow main's newest already - or why a
    person has to do it."""
    ends = set(mains) - {named for name, text in mains.items() for named in follows(app, text) - {name}}
    if len(ends) != 1:
        return {}, f"main has {len(ends)} migrations nothing follows"
    newest = ends.pop()
    if any(re.search(r"^\s*replaces\s*=", text, re.MULTILINE) for text in ours.values()):
        return {}, "one of this branch's replaces others (a squash)"
    order = sorted(ours)
    first = max(int(name[:4]) for name in mains) + 1
    renamed = {name: f"{first + at:04d}{name[4:]}" for at, name in enumerate(order)}
    changed = {}
    for name in order:
        text, named = ours[name], follows(app, ours[name]) - {name}
        if not named:
            return {}, f"{name} follows no migration of its application"
        if not named & set(ours):   # the first of this branch's
            for old in named - {newest}:
                text = _named(app, old).sub(lambda m: m.group(1) + newest, text)
        text = _named(app, r"\d{4}_\w+").sub(lambda m: m.group(1) + renamed.get(m.group(4), m.group(4)), text)
        if text != ours[name] or renamed[name] != name:
            changed[name] = (renamed[name], text)
    return changed, None


def _rename_mentions(app, old, new, unique, unmerged):
    """Every other file that names the migration: a test, a document. A name
    two applications have is only changed where the application is named."""
    listed = git("grep", "-l", "-I", "-w", "-F", old, "--", ".", check=False).stdout.splitlines()
    for path in listed:
        with open(path, encoding="utf-8", newline="") as handle:
            text = handle.read()
        fixed = _named(app, old).sub(lambda m: m.group(1) + new, text)
        fixed = re.sub(rf"\b{app}/migrations/{old}\b", f"{app}/migrations/{new}", fixed)
        if unique:
            fixed = re.sub(rf"\b{old}\b", new, fixed)
        if fixed != text:
            write(path, fixed)
            if path not in unmerged:   # `git add` would call it resolved
                git("add", "--", path)


def renumber_migrations(base):
    """The migrations of every application both `base` and this branch added
    to. Returns the notes to print."""
    notes, moved = [], False
    listed = git("ls-files").stdout.splitlines()
    unmerged = set(conflicted_files())
    here = migrations_in(listed)
    for folder, (app, names) in sorted(migrations_in(git("ls-tree", "-r", "--name-only", base).stdout.splitlines()).items()):
        ours = here.get(folder, (app, set()))[1] - names
        if not ours:
            continue
        paths = {name: f"{folder}/{name}.py" for name in ours}
        if unmerged & set(paths.values()):
            notes.append(f"  {folder}: a migration still conflicts - resolve it, then run this again")
            continue
        texts = {}
        for name, path in paths.items():
            with open(path, encoding="utf-8", newline="") as handle:
                texts[name] = handle.read()
        mains = {name: git("show", f"{base}:{folder}/{name}.py").stdout for name in names}
        changed, problem = renumber(app, mains, texts)
        moved = moved or bool(changed)
        if problem:
            notes.append(f"  {folder}: this branch's migrations are not renumbered - {problem}")
            continue
        # The last first: a new name may be the old one of the next.
        for old in sorted(changed, reverse=True):
            new, text = changed[old]
            if new != old:
                git("mv", "--", paths[old], f"{folder}/{new}.py")
            write(f"{folder}/{new}.py", text)
            git("add", "--", f"{folder}/{new}.py")
        for old in sorted(changed, reverse=True):
            new = changed[old][0]
            if new != old:
                elsewhere = sum(old in stems for _, stems in migrations_in(git("ls-files").stdout.splitlines()).values())
                _rename_mentions(app, old, new, not elsewhere, unmerged)
                notes.append(f"  {folder}: this branch's {old} is now {new}, after main's")
            else:
                notes.append(f"  {folder}: this branch's {old} follows main's newest now")
    if moved:
        notes.append("  (a database that already ran these migrations, a test server's, does not know them under "
                     "their new names: take it back before them with the code from before the merge, or start it anew)")
    return notes


def build_lines_dropped():
    """check_merge_drops.py on the staged merge: [(file, line, side)]."""
    spec = importlib.util.spec_from_file_location("check_merge_drops", os.path.join(HERE, "check_merge_drops.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    try:
        return module.check_staged() or []
    except RuntimeError as err:
        print(f"merge_main: could not check the build files: {err}")
        return []


def merging():
    return git("rev-parse", "-q", "--verify", "MERGE_HEAD", check=False).returncode == 0


def main():
    parser = argparse.ArgumentParser(
        description="Merge main into this branch and resolve the conflicts a rule can resolve.")
    parser.add_argument("--base", default="origin/main", help="what to merge (default origin/main)")
    parser.add_argument("--no-fetch", action="store_true", help="do not fetch the base first")
    parser.add_argument("-m", "--message", help="commit the merge with this subject when nothing "
                                                 "is left conflicted")
    args = parser.parse_args()

    top = git("rev-parse", "--show-toplevel", check=False)
    if top.returncode != 0:
        print("merge_main: not in a git repository")
        return 2
    os.chdir(top.stdout.strip())

    if merging():
        print("merge_main: going on with the merge in progress")
    else:
        if git("status", "--porcelain", "--untracked-files=no").stdout.strip():
            print("merge_main: uncommitted changes - commit them first, a merge would mix with them")
            return 2
        if not args.no_fetch and "/" in args.base:
            remote, branch = args.base.split("/", 1)
            if git("fetch", "-q", remote, branch, check=False).returncode != 0:
                print(f"merge_main: could not fetch {args.base}; merging the copy this clone has")
        if git("rev-parse", "-q", "--verify", args.base, check=False).returncode != 0:
            print(f"merge_main: no such base: {args.base}")
            return 2
        behind = git("rev-list", "--count", f"HEAD..{args.base}").stdout.strip()
        if behind == "0":
            notes = renumber_migrations(args.base)
            print(f"merge_main: {args.base} is already in this branch - nothing to merge"
                  + (", but migrations to renumber: staged, commit them" if notes else ""))
            for note in notes:
                print(note)
            return 0
        git("merge", "--no-commit", "--no-ff", args.base, check=False)
        if not merging():
            print(f"merge_main: git did not start the merge of {args.base}; see git status")
            return 2
        print(f"merge_main: merging {args.base} ({behind} commit(s))")

    resolved, left, notes = resolve_all()
    # What git merged without a conflict can still be wrong: the same new
    # text on both sides of an unsorted catalogue lands in it twice.
    notes += dedupe_catalogues()
    # And so are migrations of both sides that follow the same one.
    notes += renumber_migrations("MERGE_HEAD")
    notes += same_package_versions()
    move_new_heads(notes)
    labels = (("generated", "generated file(s), main's copy taken"),
              ("history", "file(s) whose header history conflicted"),
              ("english", "English catalogue(s) rebuilt from the sources"),
              ("translated", "translated catalogue(s) merged key by key"))
    for kind, label in labels:
        if resolved[kind]:
            shown = ", ".join(resolved[kind][:4])
            more = f" and {len(resolved[kind]) - 4} more" if len(resolved[kind]) > 4 else ""
            print(f"  resolved: {len(resolved[kind])} {label} - {shown}{more}")
    for note in notes:
        print(note)

    if left:
        print(f"merge_main: {len(left)} file(s) still conflict - two changes to the same lines, "
              "which only a person can decide:")
        for path in left:
            print(f"  {path}")
        print("Resolve them (git add each), then run this again: it finishes what waits on them.")
        return 1

    # A resolution that took the side which moved a block of a build file
    # loses what the other side added to the block where it was.
    dropped = build_lines_dropped()
    if dropped:
        print(f"merge_main: the staged merge leaves out {len(dropped)} build-file line(s) one side "
              "added (scripts/check_merge_drops.py):")
        for path, text, side in dropped:
            print(f"  {path}: {text}    (added by {side})")
        print("Put each back where its block is now - a block moved to another file takes the lines "
              "main added to it meanwhile - then git add and run this again. If one is meant to go, "
              "commit by hand and name it in the message: \"Dropped on purpose: <line> - <why>\".")
        return 1

    if args.message:
        git("commit", "-q", "-m", args.message)
        print("merge_main: nothing left conflicted - committed. Build, run the checks, then push.")
    else:
        print("merge_main: nothing left conflicted - the merge is staged. Build, run the checks, "
              "then commit it with a subject of your own (git commit -m \"Merge main into the "
              "<purpose> branch, and take <what>\").")
    return 0


if __name__ == "__main__":
    sys.exit(main())
