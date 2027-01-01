#!/usr/bin/env python3
"""Find what a merge dropped from one side's build files without a conflict saying so.

One branch moves a block of CMakeLists.txt into a file of its own (the
platform features into cmake/UltraCanvasPlatformFeatures.cmake); main, in the
meantime, adds a line to the block where it was. Git reports an ordinary
conflict in CMakeLists.txt - one side's `include(...)` against main's whole
block - and taking the moving side looks right, since the block is in the new
file. But main's new line is in neither: PR #1504 would have lost
`set(ULTRACANVAS_HAS_NATIVE_USER_FONTS ON)` that way, and the library would
have compiled FontFinder's install as "not available" on every platform, with
no error anywhere. A CMake line that goes missing breaks nothing at compile
time; it turns a feature off.

This compares a merge with its two parents and their merge base, over every
build file (CMakeLists.txt, *.cmake) of the whole tree. Each code line is
counted across all those files - a line moved to another file still counts -
and a line one side added is expected in the merge as often as that side made
it (a line both sides added counts once, as git merges it). One that is
missing is reported, with the file it was added to and the side that added it.

Not reported:
  * comments and blank lines, and the closing lines (endif(), else(), ...)
    that every block has;
  * a line both sides changed - one side's value against the other's
    (`set(VERSION 1.2)` here, `set(VERSION 1.3)` there): where both put
    something else in the place of the same word, or both gave the same new
    variable, option or target its value, the merge keeps one, and that was a
    choice between two edits, not a drop. Two lines that each add something
    of their own (`list(APPEND SOURCES a.cpp)` here, `list(APPEND SOURCES
    b.cpp)` there, two tests, two libraries of a target) are no such choice:
    the merge needs both;
  * a line both sides changed and the merge has with both edits - each added a
    name to the same line of a list: that line is in neither side, and holds
    exactly the words both of them put in and none that either took out. A
    merge that took one side's line is still reported;
  * a line the merge commit's message names - drop something on purpose by
    saying so: "Dropped on purpose: set(FOO ON) - FOO is gone" (whitespace
    does not matter).

    python3 scripts/check_merge_drops.py --base origin/main            # every merge commit on this branch
    python3 scripts/check_merge_drops.py --base FETCH_HEAD --head <sha> # CI: the pull request's merges
    python3 scripts/check_merge_drops.py --staged                      # the merge in progress (merge_main.py)

Exit code 0 when nothing is missing, 1 when something is, 2 when it could not
run. Standard library only.
"""

import argparse
import functools
import re
import subprocess
import sys
from collections import Counter

BUILD_FILE = re.compile(r"(?:^|/)(?:CMakeLists\.txt|[^/]+\.cmake)$")
# The lines every block closes with: present everywhere, and never what a
# merge loses on its own.
CLOSING = {"else", "endif", "endforeach", "endfunction", "endmacro", "endwhile", "endblock"}
# Commands whose first argument names what they set or add: a line of one
# with another value is the same statement edited.
STATEMENT = re.compile(r"^([A-Za-z_]\w*)\s*\(\s*([^\s()]+)(?:\s+([^\s()]+))?")
NOT_A_STATEMENT = {"if", "elseif", "while", "else", "endif", "foreach", "message", "return"}
# ... and the ones whose first argument is a sub-command or a keyword
# (`list(APPEND SOURCES`, `add_test(NAME x`): the second one is the name.
TWO_WORD_NAME = {"add_custom_command", "add_test", "export", "file", "install", "list", "set_property", "string"}
# Commands that give a name one value: of two new ones for the same name the
# merge keeps one. Every other command adds to what is there.
ONE_VALUE = {"add_custom_target", "add_executable", "add_library", "cmake_minimum_required", "find_file",
             "find_library", "find_package", "find_path", "find_program", "function", "macro", "option", "project",
             "set"}
# What two edits of one line are compared by: a parenthesis, a quote, a word.
WORD = re.compile(r'[()"]|[^\s()"]+')
PURPOSE = re.compile(r"^\s*dropped on purpose:\s*(.+)$", re.IGNORECASE | re.MULTILINE)


def git(*args, input=None):
    r = subprocess.run(["git", *args], capture_output=True, input=input)
    if r.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)}: {r.stderr.decode('utf-8', 'replace').strip()}")
    return r.stdout


def strip_comment(line):
    """The line without a CMake comment (a # outside quotes)."""
    quoted = False
    escaped = False
    for i, c in enumerate(line):
        if escaped:
            escaped = False
        elif c == "\\":
            escaped = True
        elif c == '"':
            quoted = not quoted
        elif c == "#" and not quoted:
            return line[:i]
    return line


def normalise(line):
    """A code line as it is compared - whitespace collapsed, the comment
    gone - or None for a line that is not counted."""
    text = " ".join(strip_comment(line).split())
    if not text or text == ")":
        return None
    m = re.match(r"^([A-Za-z_]\w*)\s*\(\s*\)$", text)
    if m and m.group(1).lower() in CLOSING:
        return None
    return text


def key_of(text):
    m = STATEMENT.match(text)
    if not m or m.group(1).lower() in NOT_A_STATEMENT:
        return None
    command, name, second = m.groups()
    if command.lower() in TWO_WORD_NAME and second:
        name += f" {second}"
    return f"{command.lower()}({name}"


class Tree:
    """The build files of one version: each line's count over all of them,
    and per file."""

    def __init__(self, files):
        self.total = Counter()
        self.per_file = {}
        for path, text in files.items():
            counts = Counter()
            for line in text.splitlines():
                n = normalise(line)
                if n is not None:
                    counts[n] += 1
            self.per_file[path] = counts
            self.total.update(counts)


def read_blobs(shas):
    """{sha: text} through one `git cat-file --batch`."""
    if not shas:
        return {}
    out = git("cat-file", "--batch", input=("\n".join(shas) + "\n").encode())
    blobs, i = {}, 0
    for sha in shas:
        end = out.index(b"\n", i)
        size = int(out[i:end].split()[2])
        blobs[sha] = out[end + 1:end + 1 + size].decode("utf-8", "replace")
        i = end + 1 + size + 1
    return blobs


def commit_files(commit):
    entries = []
    for line in git("ls-tree", "-r", "-z", commit).decode("utf-8", "replace").split("\0"):
        if not line:
            continue
        meta, path = line.split("\t", 1)
        mode, kind, sha = meta.split()
        if kind == "blob" and BUILD_FILE.search(path):
            entries.append((path, sha))
    blobs = read_blobs(sorted({sha for _, sha in entries}))
    return {path: blobs[sha] for path, sha in entries}


def staged_files():
    """The index's build files; None while one of them is still conflicted."""
    entries = []
    for line in git("ls-files", "-s", "-z").decode("utf-8", "replace").split("\0"):
        if not line:
            continue
        meta, path = line.split("\t", 1)
        mode, sha, stage = meta.split()
        if BUILD_FILE.search(path):
            if stage != "0":
                return None
            entries.append((path, sha))
    blobs = read_blobs(sorted({sha for _, sha in entries}))
    return {path: blobs[sha] for path, sha in entries}


def merged_count(base, ours, theirs):
    """How often the merge has a line that stood `base` times and `ours` and
    `theirs` times on the two sides: both changes, the same change of both
    once."""
    d_ours, d_theirs = ours - base, theirs - base
    if d_ours > 0 and d_theirs > 0:
        return base + max(d_ours, d_theirs)
    if d_ours < 0 and d_theirs < 0:
        return base + min(d_ours, d_theirs)
    return base + d_ours + d_theirs


@functools.lru_cache(maxsize=None)
def words(line):
    return Counter(WORD.findall(line))


def has_both_edits(line, base, ours, theirs):
    """Whether `line` is `base` with the edits of `ours` and of `theirs`: every
    word as often as both changes make it. A word both put in (the OR before
    each side's own condition) or both took out counts once or twice."""
    m, b, o, t = words(line), words(base), words(ours), words(theirs)
    for w in m.keys() | b.keys() | o.keys() | t.keys():
        once, twice = merged_count(b[w], o[w], t[w]), max(o[w] + t[w] - b[w], 0)
        if not min(once, twice) <= m[w] <= max(once, twice):
            return False
    return True


def changed_by_both(base, ours, theirs):
    """The lines of the base both sides changed or took out, in the same file.
    (A block one side moved is gone from its file as well.)"""
    none = Counter()
    return {line for path, counts in base.per_file.items() for line, n in counts.items()
            if ours.per_file.get(path, none)[line] < n and theirs.per_file.get(path, none)[line] < n
            and ours.total[line] < base.total[line] and theirs.total[line] < base.total[line]}


def in_one_line(base, other, merged, both, text, short_of):
    """Whether the merge has the line `text` of one side together with the
    other side's edit of the same line - or two new statements of one name
    written as one - as often as `text` is short of."""
    new = [line for line, n in merged.total.items() if n - base.total[line] >= short_of]
    theirs = [line for line, n in other.total.items() if n > base.total[line]]
    edits = [(was, theirs) for was in both]
    key = key_of(text)
    if key and not any(key_of(was) == key for was in both):
        edits.append(("", [line for line in theirs if key_of(line) == key]))
    for was, others in edits:
        put_in = words(text) - words(was)
        lines = [line for line in new if not put_in - words(line)]
        if any(has_both_edits(line, was, text, t) for line in lines for t in others):
            return True
    return False


def chosen(base, other, merged, both, text):
    """Whether the merge has the other side's value where `text` has this
    side's: both put it in the place of the same word, or both gave a new name
    its first value."""
    key = key_of(text)
    if key is None:
        return False
    values = [line for line, n in merged.total.items()
              if line != text and other.total[line] > base.total[line] and key_of(line) == key]
    if not values:
        return False
    for was in both:
        if key_of(was) == key and any((words(was) - words(text)) & (words(was) - words(v)) for v in values):
            return True
    command, name = key.split("(", 1)
    if command not in ONE_VALUE or any(key_of(line) == key for line in base.total):
        return False
    return not any("${%s}" % name in line for line in (text, *values))   # set(X ${X} more) adds to X


def missing(base, ours, theirs, merged, ours_name="this branch", theirs_name="the merged branch",
            message=""):
    """[(file, line, side)] - what one side added that the merge has not."""
    allowed = {" ".join(m.split()) for m in PURPOSE.findall(message or "")}
    both = changed_by_both(base, ours, theirs)
    found = []
    for text in set(ours.total) | set(theirs.total):
        b = base.total[text]
        d_ours, d_theirs = ours.total[text] - b, theirs.total[text] - b
        if d_ours <= 0 and d_theirs <= 0:
            continue
        expected = merged_count(b, ours.total[text], theirs.total[text])
        if merged.total[text] >= max(expected, 0):
            continue
        if any(text in a or a in text for a in allowed):
            continue
        adders = [(name, tree) for name, tree, d in ((ours_name, ours, d_ours), (theirs_name, theirs, d_theirs))
                  if d > 0]
        if len(adders) == 1:
            other = theirs if d_ours > 0 else ours
            if (chosen(base, other, merged, both, text) or
                    in_one_line(base, other, merged, both, text, expected - merged.total[text])):
                continue
        for name, tree in adders:
            where = sorted(p for p, c in tree.per_file.items() if c[text] > base.per_file.get(p, Counter())[text])
            found.append((where[0] if where else "?", text, name))
    return sorted(found)


def check_commit(merge):
    parents = git("rev-list", "--parents", "-n", "1", merge).decode().split()[1:]
    if len(parents) != 2:
        return []
    ours_c, theirs_c = parents
    bases = git("merge-base", "--all", ours_c, theirs_c).decode().split()
    if not bases:
        return []
    message = git("log", "-1", "--format=%B", merge).decode("utf-8", "replace")
    return missing(Tree(commit_files(bases[0])), Tree(commit_files(ours_c)), Tree(commit_files(theirs_c)),
                   Tree(commit_files(merge)), "this branch", short(theirs_c), message)


def short(commit):
    return git("rev-parse", "--short", commit).decode().strip()


def check_staged():
    """What the merge in progress (HEAD + MERGE_HEAD, the index) would drop;
    None while a build file is still conflicted."""
    files = staged_files()
    if files is None:
        return None
    head = git("rev-parse", "HEAD").decode().strip()
    other = git("rev-parse", "MERGE_HEAD").decode().split()[0]
    bases = git("merge-base", "--all", head, other).decode().split()
    if not bases:
        return []
    return missing(Tree(commit_files(bases[0])), Tree(commit_files(head)), Tree(commit_files(other)),
                   Tree(files), "this branch", short(other))


def report(found, where):
    print(f"check_merge_drops: {where} dropped {len(found)} build-file line(s) one side added:")
    for path, text, side in found:
        print(f"  {path}: {text}    (added by {side})")
    print("Put each back where the merge left its block - a block moved to another file takes the\n"
          "lines main added to it meanwhile - or, when it is meant, name it in the merge commit's\n"
          "message: \"Dropped on purpose: <the line> - <why>\".")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--base", help="check every merge commit in <base>..<head>")
    parser.add_argument("--head", default="HEAD", help="the branch's tip (default HEAD)")
    parser.add_argument("--staged", action="store_true", help="check the merge in progress (the index)")
    args = parser.parse_args(argv)
    try:
        if args.staged:
            found = check_staged()
            if found is None:
                print("check_merge_drops: a build file is still conflicted - resolve it first")
                return 2
            if found:
                report(found, "the merge in progress")
                return 1
            print("check_merge_drops: the merge in progress keeps every build-file line both sides added")
            return 0
        if not args.base:
            parser.error("--base or --staged")
        merges = git("rev-list", "--merges", f"{args.base}..{args.head}").decode().split()
        bad = 0
        for m in merges:
            found = check_commit(m)
            if found:
                bad += 1
                report(found, f"merge {short(m)}")
        if bad:
            return 1
        print(f"check_merge_drops: clean ({len(merges)} merge commit(s) in {args.base}..{args.head})")
        return 0
    except RuntimeError as err:
        print(f"check_merge_drops: {err}")
        return 2


if __name__ == "__main__":
    sys.exit(main())
