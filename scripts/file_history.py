#!/usr/bin/env python3
"""The history of every source file, kept beside the sources instead of in them.

Until the end of 2026 a source file carried its own history in its head:
`// Version: 1.4.0 - what changed` lines, newest first, and a
`// Last Modified:` date. Every change wrote to the same line of the file, so
two branches that touched one file conflicted there even when their code did
not - a pull request that was green conflicted as soon as another one was
merged, had to take `main` in, and waited hours for its builds again.

A change now writes ONE new file, as it does for the changelogs:

    FileHistory/pending/<change>.md

        ## UltraCanvas/include/UltraCanvasWindow.h
        autoResizeToContent goes on following the content on X11

        ## Apps/ChatCube/ui/ChatCubeWindow.h
        ## Apps/ChatCube/ui/ChatCubeWindow.cpp
        recovering the ID in a window of its own beside the chats

with no number and no date. On `main`, changelog-fold.yml files each note under
its source file, gives it the file's next number and the day, and deletes the
pending file:

    FileHistory/UltraCanvas/include/UltraCanvasWindow.h.md

Only `main` writes those, so no two branches ever write the same line.

Usage:
    scripts/file_history.py show PATH...           a file's history, pending notes first
    scripts/file_history.py note PATH... -m TEXT   add a note to this branch's pending file
    scripts/file_history.py take [PATH...]         move Version lines a branch still wrote into
                                                   a file's head to this branch's pending file
                                                   (default: every file the branch changed)
    scripts/file_history.py check [--base REF [--head REF]]
                                                   the pending notes can be read, their files
                                                   exist, and the branch left the heads and the
                                                   folded histories alone
    scripts/file_history.py fold [--date DATE]     main only: number the notes and file them
"""
import argparse
import datetime
import os
import re
import subprocess
import sys

FOLDER = "FileHistory"
PENDING = f"{FOLDER}/pending"
README = f"{FOLDER}/README.md"

SLASHES = (".cpp", ".h", ".hpp", ".c", ".cc", ".mm", ".m", ".mjs", ".js", ".java", ".kt", ".swift", ".rs", ".css")
HASHES = (".cmake", ".sh", ".py", ".txt")
SEMICOLONS = (".nsi", ".nsh")       # the Windows installer

FIRST = "1.0.0"         # the file as it was created: needs no note, so it has no entry
BULLET = re.compile(r"^- \*\*(\d+(?:\.\d+)*)\*\*(?: \((\d{4}-\d{2}-\d{2})\))?(?: (.*))?$")
HEADING = re.compile(r"^##\s+`?([^`]+?)`?\s*$")


# ------------------------------------------------------------ a file's head ---

def prefix_of(path):
    if path.endswith(SLASHES):
        return "//"
    if path.endswith(HASHES) and (not path.endswith(".txt") or
                                  os.path.basename(path) == "CMakeLists.txt"):
        return "#"
    if path.endswith(SEMICOLONS):
        return ";"
    return None


def split_prose(lines, start, close, skip):
    """The history out of a text with no mark before each line - the string a
    Python file starts with, or a /* ... */ - that opens in lines[start], where
    `skip` characters are its opening. Returns (the text's lines without it,
    entries newest first, date, the line after the text)."""
    end = start
    while close not in lines[end][skip if end == start else 0:] and end + 1 < len(lines):
        end += 1
    kept, entries, date, tail, i = [lines[start]], [], None, None, start + 1
    while i <= end:
        m = re.match(r"^(\s*)(?:Version:\s*v?(\d+(?:\.\d+)*)\s*(.*)|Last Modified:\s*(\d{4}-\d{2}-\d{2}).*)$",
                     lines[i].rstrip("\r\n"))
        if not m:
            kept.append(lines[i])
            i += 1
            continue
        words = [m.group(3) or ""]
        while i < end and re.match(rf"^{m.group(1)}\s{{2,}}\S", lines[i + 1]):
            i += 1
            words.append(lines[i].strip())
        if i == end:                            # the text closes behind its history
            words[-1], tail = words[-1].split(close)[0], close + lines[i].split(close, 1)[1]
        if m.group(2):
            words[0] = re.sub(r"^[-\u2013\u2014:]+\s*", "", words[0])
            entries.append((m.group(2), " ".join(w.strip() for w in words if w.strip())))
        else:
            date = date or m.group(4)
        i += 1
        if i <= end and not kept[-1].strip() and not lines[i].strip():
            kept.pop()                          # the blank lines before and after it are one now
    if entries or date:
        last = [] if tail is not None or len(kept) < 2 or kept[-1].strip()[:len(close)] != close else [kept.pop()]
        while len(kept) > 1 and not kept[-1].strip():
            kept.pop()
        if tail is not None:
            kept[-1] = kept[-1].rstrip() + (" " if close == "*/" else "") + tail
        kept += last
    return kept, entries, date, end + 1


def split_head(path, text):
    """(text without its history, entries newest first, date) of a source file.
    An entry is (number, note). Only the comment the file starts with counts,
    and the string a Python file starts with: a `Version:` further down is
    something else."""
    prefix = prefix_of(path)
    if prefix is None or "Version:" not in text and "Last Modified:" not in text:
        return text, [], None
    block = prefix == "//" and text.startswith("/*")        # /* ... with a * before each line
    mark = r"\s*\*(?!/)" if block else re.escape(prefix)
    version = re.compile(rf"^{mark}\s*Version:\s*v?(\d+(?:\.\d+)*)\s*(.*)$")
    older = re.compile(rf"^{mark}\s*V(\d+(?:\.\d+)+):\s*(.*)$")       # how the first ones were written
    modified = re.compile(rf"^{mark}\s*Last Modified:\s*(\d{{4}}-\d{{2}}-\d{{2}})?.*$")
    more = re.compile(rf"^{mark}(?:\s{{2,}}|\t)(\S.*)$")
    field = re.compile(rf"^{mark}\s*(?:Version|Last Modified|Author|Copyright|License)\s*:")
    lines = text.splitlines(keepends=True)
    plain = block and "*/" not in lines[0] and len(lines) > 1 and not re.match(r"\s*\*", lines[1])
    kept, entries, explained, date, i = [], [], [], None, 0
    said = False                    # a Python file says what it is in a string before its comment
    while i < len(lines):
        line = lines[i].rstrip("\r\n")
        opened = None if said or not path.endswith(".py") else re.match(r'[rR]?("""|\'\'\')', line)
        if opened or plain and i == 0:
            said = True
            rest, more_entries, day, i = split_prose(lines, i, opened.group(1) if opened else "*/",
                                                     opened.end() if opened else 2)
            kept += rest
            entries += more_entries
            date = date or day
            if not opened:
                break
            continue
        if block:
            if i and not re.match(mark, line) and line.strip():
                break                                   # the block's end
        elif line.strip() and not line.startswith(prefix) and \
                not (i == 0 and line.startswith("#!")) and line != "#pragma once":
            break                                       # the code starts here
        if prefix == "#" and line.startswith("#[["):
            break
        m = version.match(line)
        old = None if m or not entries else older.match(line)
        if (m or old) and "*/" not in line:
            words = [re.sub(r"^[-\u2013\u2014:]+\s*", "", (m or old).group(2)).strip()]
            i += 1
            while i < len(lines):
                following = lines[i].rstrip("\r\n")
                n = more.match(following)
                if not n or field.match(following) or "*/" in following:
                    break
                words.append(n.group(1).strip())
                i += 1
            (entries if m else explained).append(((m or old).group(1), " ".join(w for w in words if w)))
            continue
        m = modified.match(line)
        if m and "*/" not in line:
            date = date or m.group(1)
            i += 1
            continue
        kept.append(lines[i])
        i += 1
    if not entries and date is None and len(kept) == i:
        return text, [], None
    for number, note in explained:      # `Version: 1.2.0`, and further down `V1.2.0: what changed`
        at = next((k for k, entry in enumerate(entries) if entry[0] == number), None)
        if at is None:
            key = [int(part) for part in number.split(".")]
            at = next((k for k, entry in enumerate(entries)
                       if [int(part) for part in entry[0].split(".")] < key), len(entries))
            entries.insert(at, (number, note))
        else:
            entries[at] = (number, " ".join(w for w in (entries[at][1], note) if w))
    return "".join(kept + lines[i:]), entries, date


# ---------------------------------------------------------- history files ---

def history_path(path):
    return f"{FOLDER}/{path}.md"


def read(path):
    try:
        with open(path, encoding="utf-8", newline="") as handle:
            return handle.read()
    except (OSError, UnicodeDecodeError):
        return None


def write(path, text):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(text)


def read_history(path):
    """[(number, date or None, note)] of a source file, newest first."""
    entries = []
    for line in (read(history_path(path)) or "").splitlines():
        m = BULLET.match(line)
        if m:
            entries.append((m.group(1), m.group(2), m.group(3) or ""))
    return entries


def write_history(path, entries):
    text = f"# {path}\n\n"
    for number, date, note in entries:
        text += f"- **{number}**" + (f" ({date})" if date else "") + (f" {note}" if note else "") + "\n"
    write(history_path(path), text)


def next_number(number):
    parts = number.split(".")
    parts[-1] = str(int(parts[-1]) + 1)
    return ".".join(parts)


def add_to_history(path, notes, date):
    """File `notes` (newest first) under `path`, each with its next number."""
    entries = read_history(path)
    known = {note for _number, _date, note in entries}
    for note in reversed(notes):
        if note and note not in known:
            number = next_number(entries[0][0] if entries else FIRST)
            entries.insert(0, (number, date, note))
            known.add(note)
    if entries:
        write_history(path, entries)


# ---------------------------------------------------------- pending notes ---

def parse_pending(text):
    """([([paths], note)], [errors]) of a pending file."""
    sections, errors, paths, words = [], [], [], []

    def close():
        note = " ".join(words).strip()
        if paths and note:
            sections.append((list(paths), note))
        elif paths:
            errors.append(f"no text under {paths[-1]}")
        paths.clear()
        words.clear()

    for number, line in enumerate(text.splitlines(), 1):
        m = HEADING.match(line)
        if m:
            if words:
                close()
            paths.append(m.group(1).strip().replace("\\", "/"))
        elif line.startswith("#"):
            errors.append(f"line {number}: a heading here is `## path/of/the/file`, not {line.strip()!r}")
        elif line.strip():
            if not paths:
                errors.append(f"line {number}: text before the first `## path/of/the/file`")
                continue
            words.append(line.strip())
    close()
    return sections, errors


def pending_files():
    if not os.path.isdir(PENDING):
        return []
    return sorted(f"{PENDING}/{name}" for name in os.listdir(PENDING)
                  if name.endswith(".md") and name != "README.md")


def pending_notes(path):
    return [(note, name) for name in pending_files()
            for paths, note in parse_pending(read(name) or "")[0] if path in paths]


def add_pending(name, paths, note):
    """Append a note to a pending file, once."""
    text = read(name) or ""
    if any(set(paths) <= set(there) and note == said for there, said in parse_pending(text)[0]):
        return False
    section = "".join(f"## {path}\n" for path in paths) + note + "\n"
    write(name, text + ("\n" if text else "") + section)
    return True


# -------------------------------------------------------------------- git ---

def git(*args, check=True):
    r = subprocess.run(["git", *args], capture_output=True, text=True)
    if check and r.returncode != 0:
        sys.exit(f"file_history: git {' '.join(args)} failed: {r.stderr.strip()}")
    return r.stdout.strip() if r.returncode == 0 else None


def source_at(ref, path):
    """The text of a source file in a commit; None when it is not there or is
    not UTF-8, as read() has it for the file on disk."""
    r = subprocess.run(["git", "show", f"{ref}:{path}"], capture_output=True)
    try:
        return r.stdout.decode("utf-8") if r.returncode == 0 else None
    except UnicodeDecodeError:
        return None


def branch_file():
    """The pending file of the branch checked out."""
    branch = git("rev-parse", "--abbrev-ref", "HEAD") or "change"
    name = re.sub(r"[^A-Za-z0-9]+", "-", branch.split("/")[-1]).strip("-").lower() or "change"
    return f"{PENDING}/{name}.md"


def changed(base, head="HEAD"):
    """{path: status} of what `head` changed since it left `base`."""
    out = git("diff", "--name-status", "--find-renames", f"{base}...{head}") or ""
    found = {}
    for line in out.splitlines():
        parts = line.split("\t")
        found[parts[-1]] = parts[0]
    return found


def has_histories(ref):
    return git("cat-file", "-e", f"{ref}:{README}", check=False) is not None


# --------------------------------------------------------------- commands ---

def take(paths, name):
    """Move the Version lines in the heads of `paths` into the pending file
    `name`. Returns the paths changed."""
    taken = []
    for path in paths:
        text = read(path)
        if text is None:
            continue
        rest, entries, _date = split_head(path, text)
        if rest == text:
            continue
        known = {note for _number, _day, note in read_history(path)}
        for _number, note in reversed(entries):
            if note and note not in known:
                add_pending(name, [path], note)
        write(path, rest)
        taken.append(path)
    return taken


def fold(date):
    """Number the pending notes, file them, delete the pending files; and move
    the lines a branch from before the histories still brought in a head.
    Returns the paths changed."""
    touched = []
    for path in (git("ls-files") or "").splitlines():
        if prefix_of(path) is None or path.startswith(f"{FOLDER}/"):
            continue
        text = read(path)
        if text is None:
            continue
        rest, entries, day = split_head(path, text)
        if rest == text:
            continue
        there = read_history(path)
        if there:
            add_to_history(path, [note for _number, note in entries], day or date)
        else:
            moved = [(number, day if i == 0 else None, note)
                     for i, (number, note) in enumerate(entries)]
            if any(note for _number, _day, note in moved) or moved and moved[0][0] != FIRST:
                write_history(path, moved)
        write(path, rest)
        touched += [path, history_path(path)]
    for name in pending_files():
        sections, errors = parse_pending(read(name) or "")
        if errors:
            print(f"::warning file={name}::left where it is: {'; '.join(errors)}")
            continue
        for paths, note in sections:
            for path in paths:
                add_to_history(path, [note], date)
                touched.append(history_path(path))
        os.remove(name)
        touched.append(name)
    return [path for path in dict.fromkeys(touched)]


def check(base, head):
    problems = []
    for name in pending_files():
        sections, errors = parse_pending(read(name) or "")
        problems += [f"{name}: {error}" for error in errors]
        if not sections and not errors:
            problems.append(f"{name}: holds no note")
        for paths, _note in sections:
            problems += [f"{name}: there is no {path}" for path in paths if not os.path.exists(path)]
    if base:
        fork = git("merge-base", base, head)
        if not has_histories(fork):
            print("file_history: this branch left main before FileHistory/ was there - what it wrote "
                  "into the heads of files is moved on main")
        else:
            for path, status in sorted(changed(base, head).items()):
                if path.startswith(f"{FOLDER}/"):
                    if not path.startswith(f"{PENDING}/") and path != README and status in ("A", "M"):
                        problems.append(f"{path}: written on main only - put the note into "
                                        f"{PENDING}/<change>.md")
                    continue
                text = None if status == "D" or prefix_of(path) is None else source_at(head, path)
                if text and split_head(path, text)[0] != text:
                    problems.append(f"{path}: a Version: or Last Modified: line in its head - run "
                                    "`python3 scripts/file_history.py take`, which moves it")
    for problem in problems:
        print(f"::error::{problem}")
    print(f"file_history: {len(problems)} problem(s), {len(pending_files())} pending file(s)")
    return 1 if problems else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description="The history of every source file, beside the sources.")
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("show")
    p.add_argument("paths", nargs="+")
    p = commands.add_parser("note")
    p.add_argument("paths", nargs="+")
    p.add_argument("-m", "--message", required=True)
    p = commands.add_parser("take")
    p.add_argument("paths", nargs="*")
    p.add_argument("--base", default="origin/main")
    p = commands.add_parser("check")
    p.add_argument("--base")
    p.add_argument("--head", default="HEAD")
    p = commands.add_parser("fold")
    p.add_argument("--date", default=datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d"))
    args = parser.parse_args(argv)
    here = os.getcwd()
    top = git("rev-parse", "--show-toplevel")
    if getattr(args, "paths", None):
        args.paths = [os.path.relpath(os.path.join(here, p), top).replace(os.sep, "/") for p in args.paths]
    os.chdir(top)

    if args.command == "show":
        for path in args.paths:
            print(f"{path}")
            notes, entries = pending_notes(path), read_history(path)
            for note, name in notes:
                print(f"  (pending, {os.path.basename(name)}) {note}")
            for number, date, note in entries:
                print(f"  {number}{f' ({date})' if date else ''} {note}")
            if not notes and not entries:
                print("  no notes")
        return 0
    if args.command == "note":
        missing = [path for path in args.paths if not os.path.exists(path)]
        if missing:
            print(f"file_history: there is no {', '.join(missing)}")
            return 2
        name = branch_file()
        added = add_pending(name, args.paths, " ".join(args.message.split()))
        print(f"file_history: {name}" + ("" if added else " has this note already"))
        return 0
    if args.command == "take":
        paths = args.paths
        if not paths:
            paths = [p for p, status in changed(args.base).items() if status != "D"]
            paths += (git("diff", "--name-only", "HEAD") or "").splitlines()
            paths += (git("ls-files", "--others", "--exclude-standard") or "").splitlines()
        taken = take(list(dict.fromkeys(paths)), branch_file())
        for path in taken:
            print(f"  {path}")
        print(f"file_history: {len(taken)} head(s) cleared"
              + (f", what they said is in {branch_file()}" if taken else ""))
        return 0
    if args.command == "check":
        return check(args.base, args.head)
    touched = fold(args.date)
    for start in range(0, len(touched), 200):
        git("add", "-A", "--", *[p for p in touched[start:start + 200]
                                 if os.path.exists(p) or git("ls-files", "--", p)])
    print(f"file_history: {len(touched)} file(s) changed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
