#!/usr/bin/env python3
"""Check the C++ in the component docs against the headers.

Each ```cpp block of a doc (by default Docs/UltraCanvas/*Examples*.md) is
compiled with clang++ -fsyntax-only against every public header, and its
errors are reported at the doc's own line numbers. Four kinds of C++ are
told apart:

* examples - statements and definitions, compiled as written. A snippet
  that uses a name it never declares (`container`, `window`, `label`) gets
  a declaration whose type is taken from the doc (`auto label =
  std::make_shared<UltraCanvasLabel>(...)` elsewhere in it) or guessed from
  the name; a name that can't be typed is listed as context, not as an
  error. Such a name is a local of the snippet's statements, or a member
  when a `[this]` lambda uses it, as it would be in the application. A
  name before `<` that C++20 takes for a template's (`globalIdx <
  static_cast<int>(n)`, where clang reports "expected '>'" and not the
  name) is found from the line of that error. A framework class's member
  defined out of line (`void
  UltraCanvasUIElement::Render(...) {`) is compiled in the class's
  namespace, and a line that is only a macro call without `;`
  (`ULTRACANVAS_DEFINE_ELEMENT_PLUGIN(Init)`) at file scope.
* API listings - declarations copied from a class
  (`void SetText(const std::string& text);`). Each must be a member of a
  class the doc uses, or a free function (in the namespace the listing is
  written in, `namespace QRCodeUtils { ... }`; written in none, in
  UltraCanvas or in the global namespace, where the modules with a prefix
  have theirs - `UltraCrypt_Hash`, `UltraNet_HttpGet`), with that exact
  signature. A constructor listed as `= delete` must be one the class does
  not have.
  A block of only fields (`std::function<void()> onClick;`) is a listing
  when most of its names are members of the doc's classes, and local
  variables of an example otherwise.
* copies of a type - `struct X { ... };`, `enum class X { ... };` or a
  class outline, where X is a type of the headers: its fields and
  enumerators must exist in the real X, and its functions with their
  signatures.
* prose - a `Name(` in backticks must be a function of some framework
  header (public, plugin, backend, platform or dialog), of a header the doc
  includes, or of the doc's doc-check comment. A name with a space before
  its parenthesis (`Strong (9)`) is a word, not a call; an OS or library
  function is written without the `(`.

A doc can declare what its snippets assume and the checker can't guess, in
an HTML comment (not rendered):

    <!-- doc-check: void CreateFolder(); std::shared_ptr<UltraCanvasTreeView> tree; -->

A function is declared for every block; a variable is given to the blocks
that use it without declaring it. A line of the comment that starts with
`#define` defines a macro the build would (`#define MYAPP_VERSION "1.0.0"`
for a `target_compile_definitions`). A snippet's `#include <...>` or
`#include "..."` is honoured where this machine has the header (the include
paths cover the plugin directories, so a plugin header such as
`#include "UltraCanvasVectorConverter.h"` resolves), and its `#if` /
`#ifdef` / `#else` / `#endif` and `#define` lines stay where they are, so
code for another platform (`#ifdef _WIN32 ... WinMain ... #endif`) is left
out.

Missing `#include` targets are reported too.

A header can opt an example in its comments into the same check, so that
the sketch at the top of a header cannot drift from the API under it
either. A `// doc-check: example` line marks it; the example is the comment
lines after the marker that are indented two spaces or more past the `//`,
up to the first line of prose or code, and a bare `//` is a blank line of
it. Any other `// doc-check: ...` line in the header declares what its
examples assume, as the HTML comment does in a doc:

    // doc-check: std::shared_ptr<UltraCanvasToolbar> taskbar;
    // doc-check: example
    //   for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows())
    //       taskbar->AddToggleButton(std::to_string(w.id), "", w.iconFile);

Errors are reported at the header's own lines. --all checks every marked
header under UltraCanvas/include, UltraCanvas/Plugins and VirtualFS/include;
a header named on the command line is checked the same way. A header's
example is not required: the marker is for the ones worth keeping right.

Needs clang++ and pkg-config (cairo, pango, glib); Linux. The first run
builds a precompiled header of all public headers in --work (about 1 min).

    python3 scripts/check_doc_examples.py                 # all Examples docs
    python3 scripts/check_doc_examples.py Docs/UltraCanvas/UltraCanvasButtonExamples.md
    python3 scripts/check_doc_examples.py --show-context  # also untyped names

Exit status 1 when a doc has findings.

CI (.github/workflows/doc-examples.yml) checks every doc - all of
Docs/UltraCanvas/*.md but the changelog, the module docs listed in
CHECKED_MODULE_DOCS (Docs/Modules/<Name>/*.md) and the marked headers -
and fails only on findings that
are not in scripts/doc_examples_baseline.txt. The component docs all pass;
the design documents (a name with Proposal, Plan or Investigation in it)
describe APIs not written yet, so their code is listed there until the API
exists. An entry that stops being found says the doc has caught up, and
fails the strict run until the file is rewritten, so the file is always the
list of what the proposals still wait for:

    python3 scripts/check_doc_examples.py --all --strict
    python3 scripts/check_doc_examples.py --all --update-baseline   # after fixing some
    python3 scripts/check_doc_examples.py --update-baseline Docs/UltraCanvas/XProposal.md
                                          # that doc's entries replaced, the rest kept

A baseline entry is the doc and the message, without the line, so editing
elsewhere in a doc does not disturb it, and without the `UltraCanvas::` one
clang puts before a type and another leaves out, so the clang on the runner
does not disturb it either. The file only shrinks: fix a doc's findings and
rewrite it, never add to it to let a new one through.

--update-baseline is the only way to write the file. Each doc's entries
end in a line that signs them, and a block whose entries do not match it -
one edited by hand, spliced from another run, or merged line by line -
fails --strict with a message naming the docs to regenerate. One signature
per doc rather than per file, so a merge that brings another doc's
rewritten block from main stays valid. The entries are a multiset (a
message a doc repeats is listed as often), which a hand merge loses first.
"""
# Version: 1.11.3 - `extern "C"` is a definition at file scope, not a statement;
#                 the UltraIM module doc is checked (CHECKED_MODULE_DOCS)
# Version: 1.11.1 - the AudioFX module doc is checked (CHECKED_MODULE_DOCS)
# Version: 1.11.0 - a listed free function may be the global namespace's (the
#                 modules whose functions carry a prefix, not a namespace:
#                 all 66 of the UltraCrypt README's were reported as unknown);
#                 a constructor listed `= delete` is checked to be absent,
#                 not present; the UltraCrypt module docs are checked
# Version: 1.10.2 - the UltraMessage module doc is checked (CHECKED_MODULE_DOCS): two of
#                 its examples called functions of the reader's without declaring them
# Version: 1.10.1 - the UltraNet module docs are checked (CHECKED_MODULE_DOCS):
#                 its README's examples had six mistakes nothing compiled
# Version: 1.10.0 - UltraAI/include is on the include path and in the
#                 header index, for the UltraAI module docs
# Version: 1.9.0 - the baseline is signed per doc, and --update-baseline is
#                 the only way to write it: a hand-edited block fails
#                 --strict naming its doc; with docs named, --update-baseline
#                 replaces their entries and keeps the rest, so a partial
#                 run can update the file
# Version: 1.8.0 - a baseline key drops the UltraCanvas:: a clang writes before
#                 a type's name, so the file holds under clang 14 and 18 alike
# Version: 1.7.0 - the shared precompiled header is reused by what it was
#                 built from (the headers' content, the flags, clang), not by
#                 mtimes, and --pch-key prints that, so CI can cache it
# Version: 1.6.0 - a baseline entry no longer found fails --strict until the
#                 file is rewritten (--all also for a doc that is gone); the
#                 reported errors come from a -fno-spell-checking pass, so an
#                 undeclared name is one finding, not a chain of them in the
#                 terms of clang's guess at what was meant; a design doc's
#                 unknown type is a finding, not the reader's own type
# Version: 1.5.0 - a header's `// doc-check: example` comment is checked too
# Version: 1.4.0 - a name the checker declares is a member when a [this]
#                 lambda uses it; a name clang misreads as a template's
#                 (`name <`) is declared from the parse error that follows
# Version: 1.3.1 - --all covers the design documents too; their findings
#                 are baselined until their APIs exist
# Version: 1.3.0 - a member of a header class defined out of line goes in
#                 its namespace; a file-scope macro line is a definition; a
#                 listing may be in a top-level namespace the headers define;
#                 prose may name any framework header's function;
#                 `auto x = UltraCanvas::CreateX(...)` is typed
# Version: 1.2.0 - --all, --strict and the baseline, for CI
# Version: 1.1.1 - a copied type is checked against every type of its name, judged by
#                  the best match (BlendMode is three enums)
# Version: 1.1.0 - a snippet's #if blocks and #defines are kept in place, a
#                 doc-check comment can #define a macro, and prose may name
#                 what the doc's own headers and doc-check comment declare;
#                 `Name (` with a space is prose, not a call
# Version: 1.0.1 - a snippet's #include "..." is honoured, not only <...>
# Last Modified: 2026-12-27
# Author: UltraCanvas Framework

import argparse
import collections
import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INCLUDE = ROOT / "UltraCanvas" / "include"

# Headers that don't compile on their own: left out of the shared header.
STANDALONE_EXCLUDED = {
    "Plugins/LaTeX/UltraCanvasLaTeXBackend.h",
}

SYSTEM_HEADERS = [
    "iostream", "sstream", "fstream", "iomanip", "random", "map", "set",
    "unordered_map", "thread", "chrono", "numeric", "cmath", "algorithm",
    "functional", "memory", "string", "vector", "array", "optional",
    "filesystem", "atomic", "mutex", "cstdio", "cstdlib", "cstring",
    "type_traits",
]

DEFINES = [
    "ULTRACANVAS_PLATFORM_Linux=1", "ULTRACANVAS_ENABLE_AUDIO=1",
    "ULTRACANVAS_ENABLE_GL=1", "ULTRACANVAS_HAS_DATABASE=1",
    "ULTRACANVAS_HAS_NET=1", "ULTRACANVAS_HAS_ULTRAWIN=1",
    "ULTRACANVAS_HAS_VIRTUALFS", "ULTRACANVAS_PLUGIN_LATEX=1",
    "HAS_LIBRSVG=1", "HAS_LIBVIPS=1",
    "ULTRACANVASEPSPLUGIN_AVAILABLE=1", "ULTRACANVASXARPLUGIN_AVAILABLE=1",
    "ULTRACANVASVECTORPLUGIN_AVAILABLE=1", "ULTRACANVAS_HAS_EPS_PLUGIN=1",
    "ULTRACANVAS_HAS_XAR_PLUGIN=1", "ULTRACANVAS_HAS_VECTOR_PLUGIN=1",
]

INCLUDE_DIRS = [
    INCLUDE, ROOT / "UltraCanvas", ROOT / "UltraCanvas" / "Plugins",
    ROOT / "UltraCanvas" / "Plugins" / "Vector",
    ROOT / "UltraCanvas" / "Plugins" / "Vector" / "XAR",
    ROOT / "UltraCanvas" / "Plugins" / "Vector" / "EPS",
    ROOT / "UltraCanvas" / "third_party", ROOT / "VirtualFS" / "include",
    ROOT / "Apps" / "DemoApp",
    ROOT / "UltraAI" / "include",   # the UltraAI module docs (Docs/Modules/UltraAI)
    # VideoFX and its UltraCanvas bridges (VideoFXUltraCanvasFormats.h: a
    # video's Save as), which the viewer and FileLoader docs show registered
    ROOT / "VideoFX" / "include", ROOT / "VideoFX" / "ultracanvas",
    ROOT / "UltraSite" / "include",   # the UltraSite module doc (Docs/Modules/UltraSite)
]

KEYWORDS = {
    "return", "else", "if", "for", "while", "switch", "do", "try", "catch",
    "new", "delete", "throw", "case", "co_return", "co_await", "sizeof",
    "typeid", "decltype", "static_assert", "default", "goto", "using",
    "public", "private", "protected", "operator", "template", "typename",
}

GEN = "__gen__"          # #line file name of generated lines

# The preprocessor lines of a snippet that are compiled where they stand:
# conditionals, so that another platform's code drops out, and macros.
PP_IN_PLACE = re.compile(r"\s*#\s*(if|ifdef|ifndef|elif|elifdef|elifndef|else|endif|define|undef)\b")
DOC_CHECK = re.compile(r"<!--\s*doc-check:(.*?)-->", re.S)
# The "owner" of a listed free function found in the global namespace (None
# is one found in the namespace the listing is written in).
GLOBAL_NS = ""


# --------------------------------------------------------------------------
# Compiler setup

def pkg_cflags():
    try:
        out = subprocess.run(["pkg-config", "--cflags", "cairo", "pango", "glib-2.0",
                              "freetype2", "harfbuzz"], capture_output=True, text=True, check=True).stdout
        return out.split()
    except (OSError, subprocess.CalledProcessError):
        return []


def base_flags():
    flags = ["-std=gnu++20", "-w", "-ferror-limit=0", "-fno-caret-diagnostics",
             "-fno-diagnostics-fixit-info"]
    flags += ["-D" + d for d in DEFINES]
    flags += ["-I" + str(d) for d in INCLUDE_DIRS]
    return flags + pkg_cflags()


# The flags of the pass whose errors are reported. Clang's spell-checking
# "corrects" an undeclared name to a near-miss and goes on with that, so one
# missing name fails again on every line below in the near-miss's terms
# (`no member named 'Host' in 'PacketModel'` for a `PacketNodeRole` that does
# not exist). Off, the name is one finding, and the finding's wording does
# not change when a header gains a type of a similar name. The passes that
# resolve a snippet's names (see Doc.check_examples) keep spell-checking on:
# clang's `did you mean '__dc_b3::Name'` is how a snippet is tied to a name
# an earlier snippet of the doc declared.
def report_flags(flags):
    return flags + ["-fno-spell-checking"]


def public_headers():
    return sorted(str(p.relative_to(INCLUDE)).replace(os.sep, "/") for p in INCLUDE.rglob("*.h"))


def header_roots():
    """The directories whose headers the shared header may pull in: the
    include roots, each once (a root inside another is covered by it). It
    lists include/ for the shared header, but a public header includes
    further ones - UltraCanvasImage.h takes libspecific/Cairo/ImageCairo.h -
    so every header under the roots counts."""
    return [d for d in INCLUDE_DIRS if d.exists()
            and not any(o != d and d.is_relative_to(o) for o in INCLUDE_DIRS)]


def umbrella_text():
    headers = [h for h in public_headers() if h not in STANDALONE_EXCLUDED]
    text = "".join('#include "%s"\n' % (INCLUDE / h) for h in headers)
    text += "".join("#include <%s>\n" % h for h in SYSTEM_HEADERS)
    return text + "using namespace UltraCanvas;\n"


# The files under the include roots a header may include, for pch_key.
HEADER_SUFFIXES = {".h", ".hpp", ".hh", ".hxx", ".inl", ".inc", ".ipp", ".tcc"}
# The mtime the checker gives the shared header's own source file, so that
# one restored from a cache is the file the precompiled header records.
FIXED_MTIME = 946684800        # 2000-01-01T00:00:00Z


def pch_key(flags, clang):
    """What the shared precompiled header is built from, as one digest: its
    text, the flags, the clang, and the content of every header under the
    roots. The same key means the same header, wherever and whenever it was
    built, so it is what a run reuses the header by, and what CI caches it
    under (--pch-key).

    Clang itself holds a precompiled header to the mtime and size of every
    file it read, and refuses it ("has been modified") when one differs, so
    a cached header serves a run only where those files carry the mtimes
    they had when it was built: doc-examples.yml gives every tracked file
    one fixed mtime before the check for that. Where it is refused all the
    same, pch_usable sees to it that it is built again."""
    h = hashlib.sha1()
    h.update(umbrella_text().encode())
    h.update("\0".join(flags).encode())
    h.update(subprocess.run([clang, "--version"], capture_output=True, text=True).stdout.encode())
    for root in header_roots():
        for p in sorted(p for p in root.rglob("*") if p.suffix in HEADER_SUFFIXES and p.is_file()):
            h.update(str(p.relative_to(ROOT)).encode())
            h.update(p.read_bytes())
    return h.hexdigest()[:16]


def pch_usable(work, header, flags, clang):
    """Whether a compile against the precompiled header goes through: the
    key says what it was built from, this that clang here takes it. One
    whose files have other mtimes now (a header touched since, a cached one
    against a checkout the workflow did not give the fixed mtimes), or built
    by another clang, or with system headers since updated, is refused with
    "has been modified" and built again."""
    probe = work / "probe.cpp"
    probe.write_text("")
    proc = subprocess.run([clang] + flags + ["-include-pch", str(header) + ".pch", "-fsyntax-only", str(probe)],
                          capture_output=True, text=True)
    return proc.returncode == 0


def build_pch(work, name, flags, clang):
    """The shared precompiled header, built unless the one in --work is of
    the same key (see pch_key) and compiles here."""
    header = work / ("%s.h" % name)
    pch = work / ("%s.h.pch" % name)
    stamp = work / ("%s.stamp" % name)
    key = pch_key(flags, clang)
    if pch.exists() and stamp.exists() and header.exists() and stamp.read_text() == key:
        os.utime(header, (FIXED_MTIME, FIXED_MTIME))
        if pch_usable(work, header, flags, clang):
            return header
    header.write_text(umbrella_text())
    os.utime(header, (FIXED_MTIME, FIXED_MTIME))
    proc = subprocess.run([clang] + flags + ["-x", "c++-header", str(header), "-o", str(pch)],
                          capture_output=True, text=True)
    if proc.returncode != 0:
        sys.exit("cannot build the shared header %s:\n%s" % (name, proc.stderr[-4000:]))
    stamp.write_text(key)
    return header


# --------------------------------------------------------------------------
# C++ text

def clean_lines(lines):
    """The lines with comments removed and string and char literals blanked,
    so that braces and keywords in them don't count."""
    out = []
    in_block = False
    for line in lines:
        res = []
        i = 0
        n = len(line)
        while i < n:
            c = line[i]
            if in_block:
                if line.startswith("*/", i):
                    in_block = False
                    i += 2
                else:
                    i += 1
                continue
            if line.startswith("//", i):
                break
            if line.startswith("/*", i):
                in_block = True
                i += 2
                continue
            if c == '"' or (c == "'" and not (i > 0 and line[i - 1].isalnum())):
                quote = c
                res.append(c)
                i += 1
                while i < n and line[i] != quote:
                    i += 2 if line[i] == "\\" else 1
                res.append(quote)
                i += 1
                continue
            res.append(c)
            i += 1
        out.append("".join(res))
    return out


def split_top(text, sep=","):
    """Splits at `sep` outside (), <>, [], {}."""
    parts, depth, cur = [], 0, []
    for c in text:
        if c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
        if c == sep and depth == 0:
            parts.append("".join(cur))
            cur = []
        else:
            cur.append(c)
    parts.append("".join(cur))
    return [p.strip() for p in parts if p.strip()]


def statements(text):
    """Top-level statements of cleaned text: split at ';' outside brackets,
    and after a '}' that closes a body not followed by ';'."""
    out, depth, cur = [], 0, []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        cur.append(c)
        if c in "({[":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                rest = text[i + 1:].lstrip()
                if not rest.startswith((";", ",", ")", "else", "while", "catch")) and \
                        not re.match(r"^\w+\s*[;,=]", rest):
                    out.append("".join(cur).strip())
                    cur = []
        elif c == ";" and depth == 0:
            out.append("".join(cur).strip())
            cur = []
        i += 1
    rest = "".join(cur).strip()
    if rest:
        out.append(rest)
    return [s for s in out if s and s != ";"]


def flatten_templates(text):
    """`std::function<void(int)>` -> `std::function<>`, for pattern tests."""
    prev = None
    while prev != text:
        prev = text
        text = re.sub(r"<[^<>]*>", "\x01", text)
    return text.replace("\x01", "<>")


# --------------------------------------------------------------------------
# What the headers declare

class HeaderIndex:
    TYPE_DEF = re.compile(
        r"\bnamespace\s+([\w:]+)\s*\{"
        r"|\b(?:class|struct|union)\s+(?:\[\[[^\]]*\]\]\s*)?(?:alignas\s*\([^)]*\)\s*)?"
        r"(?:[A-Z][A-Z0-9_]*_(?:API|EXPORT)\s+)?(\w+)\s*(?:final\s*)?(?::[^;{}()]*)?\{"
        r"|\benum\s+(?:class\s+|struct\s+)?(\w+)\s*(?::\s*[\w:\s]+)?\{"
        r"|([{}])")

    def __init__(self):
        self.text = {}
        for root in (INCLUDE, ROOT / "UltraCanvas" / "Plugins", ROOT / "UltraAI" / "include"):
            for p in root.rglob("*.h"):
                try:
                    self.text[p] = p.read_text(encoding="utf-8", errors="replace")
                except OSError:
                    pass
        self.qualified = {}     # short type name -> {qualified names}
        self.defined_in = {}    # qualified type name -> header path
        self.namespaces = set()
        for path, text in self.text.items():
            self._scan(path, text)
        blob = "\n".join(self.text.values())
        self.functions = set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", blob))
        # Prose may name a function of any framework header, not only the
        # public ones the types come from: a backend's
        # (libspecific/Cairo/ImageCairo.h, which UltraCanvasImage.h
        # includes), a platform's (OS/MSWindows/...), a dialog's (dialogs/).
        for p in (ROOT / "UltraCanvas").rglob("*.h"):
            if p in self.text or "third_party" in p.parts:
                continue
            try:
                extra = p.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            self.functions |= set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", extra))
        self.types = set(self.qualified)
        self.types |= set(re.findall(r"\busing\s+([A-Za-z_]\w*)\s*=", blob))
        self.types |= set(re.findall(r"\btypedef\b[^;]*\b([A-Za-z_]\w*)\s*;", blob))
        self.factories = {}
        for m in re.finditer(r"std::shared_ptr<\s*([\w:]+)\s*>\s+(Create\w*)\s*\(", blob):
            self.factories.setdefault(m.group(2), m.group(1))

    def _scan(self, path, text):
        code = "\n".join(l if not l.lstrip().startswith("#") else "" for l in clean_lines(text.splitlines()))
        stack = []
        for m in self.TYPE_DEF.finditer(code):
            ns, cls, enum, brace = m.groups()
            scope = [n for kind, n in stack if kind in ("ns", "cls")]
            if ns:
                stack.append(("ns", ns))
                self.namespaces.add("::".join(scope + [ns]))
            elif cls or enum:
                name = cls or enum
                q = "::".join(scope + [name])
                self.qualified.setdefault(name, set()).add(q)
                self.defined_in.setdefault(q, path)
                stack.append(("cls" if cls else "blk", name))
            elif brace == "{":
                stack.append(("blk", None))
            elif brace == "}" and stack:
                stack.pop()

    def qualify(self, name, prefer_ns=None):
        qs = sorted(self.qualified.get(name, ()), key=lambda q: (q.count("::"), q))
        if prefer_ns:
            pref = [q for q in qs if q.startswith(prefer_ns + "::")]
            if pref:
                return pref
        return qs

    def is_final(self, q):
        path = self.defined_in.get(q)
        name = q.split("::")[-1]
        return bool(path) and re.search(r"\b(?:class|struct)\s+%s\s+final\b" % re.escape(name), self.text[path]) is not None

    def header_lines(self, name, owner_q=None):
        """Declarations of `name(` for the report: in the header that
        defines `owner_q` when there is one."""
        out = []
        pat = re.compile(r"^\s*(?:[\w:<>,\*&\s\[\]]+\s)?[\*&]?~?%s\s*\(" % re.escape(name))
        paths = [self.defined_in[owner_q]] if owner_q in self.defined_in else list(self.text)
        for path in paths:
            for i, line in enumerate(self.text[path].splitlines(), 1):
                stripped = line.strip()
                if pat.search(line) and not stripped.startswith(("//", "*", "return")) and "->" not in stripped:
                    out.append("%s:%d: %s" % (path.relative_to(ROOT), i, stripped))
        return out


# --------------------------------------------------------------------------
# Markdown

class Block:
    def __init__(self, first_line, lines):
        self.first = first_line          # doc line number of lines[0]
        self.lines = lines
        self.index = 0
        self.context = {}
        self.bad_context = set()
        self.members = set()        # context names a [this] lambda uses: members, not locals
        self.uses = set()           # using __dc_bK::X; for a type an earlier block defined

    def last(self):
        return self.first + len(self.lines) - 1


def read_blocks(path):
    lines = path.read_text(encoding="utf-8").splitlines()
    blocks = []
    i = 0
    while i < len(lines):
        m = re.match(r"^(\s*)```\s*([\w+]*)\s*$", lines[i])
        if not m:
            i += 1
            continue
        indent, lang = len(m.group(1)), m.group(2).lower()
        j = i + 1
        body = []
        while j < len(lines) and not re.match(r"^\s*```\s*$", lines[j]):
            line = lines[j]
            body.append(line[indent:] if line[:indent].strip() == "" else line)
            j += 1
        if lang in ("cpp", "c++", "cxx", "cc"):
            blocks.append(Block(i + 2, body))
        i = j + 1
    for n, b in enumerate(blocks):
        b.index = n
    return lines, blocks


# A header's comment opts an example into the check with a marker line; other
# doc-check lines declare what its examples assume.
HEADER_EXAMPLE = re.compile(r"^\s*//\s*doc-check:\s*example\s*$")
HEADER_DECLS = re.compile(r"^\s*//\s*doc-check:(?!\s*example\s*$)(.*)$")
# Where --all looks for marked headers.
HEADER_ROOTS = [INCLUDE, ROOT / "UltraCanvas" / "Plugins", ROOT / "VirtualFS" / "include"]


def read_header_examples(path):
    """A header's marked examples, as blocks at the header's own lines:
    (lines, blocks, declarations, problems). An example is the comment lines
    after `// doc-check: example`, indented past the comment's prose (two
    spaces or more after the `//`, as the headers write them), up to the
    first line that is code or prose again; a bare `//` is a blank line of
    it. The other `// doc-check: ...` lines of the header declare what its
    examples assume, as a doc's HTML comment does."""
    lines = path.read_text(encoding="utf-8").splitlines()
    blocks, decls, problems = [], [], []
    for i, line in enumerate(lines):
        m = HEADER_DECLS.match(line)
        if m:
            decls.append(m.group(1).strip())
            continue
        if not HEADER_EXAMPLE.match(line):
            continue
        body, indent = [], None
        for later in lines[i + 1:]:
            m = re.match(r"^\s*//(.*)$", later)
            if not m:
                break
            text = m.group(1)
            if not text.strip():
                body.append("")
                continue
            lead = len(text) - len(text.lstrip(" "))
            if lead < (indent or 2):
                break
            indent = indent or lead
            body.append(text[indent:])
        while body and not body[-1].strip():
            body.pop()
        if body:
            blocks.append(Block(i + 2, body))
        else:
            problems.append((i + 1, "doc-check: example has no example under it (its lines are "
                                    "indented two spaces or more past the `//`)"))
    for n, b in enumerate(blocks):
        b.index = n
    return lines, blocks, decls, problems


def marked_headers():
    """The headers with a `// doc-check: example`, which --all checks too."""
    out = []
    for base in HEADER_ROOTS:
        for p in base.rglob("*.h"):
            if "third_party" in p.parts:
                continue
            text = p.read_text(encoding="utf-8", errors="replace")
            if "doc-check:" in text and any(HEADER_EXAMPLE.match(l) for l in text.splitlines()):
                out.append(p)
    return sorted(out)


# --------------------------------------------------------------------------
# Chunks of a block

TYPE_PART = r"(?:[\w:]+(?:\s*<[^;{}()]*>)?[\s\*&]+)+"
FUNC_HEAD = re.compile(r"^(?:\[\[\w+\]\]\s*)?(?:(?:static|inline|virtual|constexpr|explicit|friend|extern)\s+)*"
                       r"(?:" + TYPE_PART + r")?(?:[\w]+(?:<[^;{}()]*>)?::)*~?(?:operator\s*\S+|\w+)\s*\(")


def is_function_head(head):
    """True for `void Foo(int x) const` / `Foo::Foo(...) : a(1)`, ahead of a `{`."""
    head = head.strip()
    if not head or "=" in head.split("(")[0]:
        return False
    first = re.match(r"[\w:~\[]+", head)
    if not first or first.group(0) in KEYWORDS:
        return False
    m = FUNC_HEAD.match(head)
    if not m:
        return False
    name = re.search(r"(~?\w+)\s*\($", m.group(0))
    if name is None or name.group(1) in KEYWORDS:
        return False
    return bool(m.group(0)[:name.start(1)].strip())


def is_member_head(head):
    """`int Get() const`, `void F() override`: only a class member is written so."""
    tail = head[head.rfind(")") + 1:] if ")" in head else ""
    return bool(re.search(r"\b(const|override|final)\b", tail)) or bool(re.match(r"^\s*virtual\b", head))


def is_namespace_declaration(text):
    """A function declaration that belongs at namespace scope (`inline T F();`,
    `void F(const std::string& id);`), not a local variable (`std::string s(text);`)."""
    d = parse_decl(text)
    if not d or d["ctor"] or not d["ret"] or d["ret"] == "auto":
        return False
    if re.search(r"\b(inline|static|extern)\b", d["pre"] + " " + d["ret"]):
        return True
    named = [re.match(r"^(?:const\s+)?[\w:]+(?:<>)?(?:\s*[\*&]+\s*|\s+)(?:const\s+)?\w+(?:\s*\[\s*\w*\s*\])?$",
                      flatten_templates(p).strip()) for p in d["params"]]
    return all(named)


def chunk_block(clean):
    """Splits a block into ('pp'|'def'|'stmt', first, last) chunks by line."""
    chunks = []
    n = len(clean)
    i = 0
    while i < n:
        code = clean[i].strip()
        if not code:
            i += 1
            continue
        if code.startswith("#"):
            j = i
            while clean[j].rstrip().endswith("\\") and j + 1 < n:
                j += 1
            chunks.append(("pp", i, j))
            i = j + 1
            continue
        # `ULTRACANVAS_DEFINE_ELEMENT_PLUGIN(Init)`: a macro written at file
        # scope, with no ';' (a statement always has one), defines something.
        if re.match(r"^[A-Z][A-Z0-9_]{2,}\s*\(.*\)$", code) and code.count("(") == code.count(")"):
            chunks.append(("def", i, i))
            i += 1
            continue
        depth_brace = depth_paren = 0
        kind = None
        head = []
        j = i
        done = False
        while j < n and not done:
            seg = clean[j]
            for k, c in enumerate(seg):
                if c == "(":
                    depth_paren += 1
                elif c == ")":
                    depth_paren -= 1
                elif c == "{":
                    if depth_brace == 0 and depth_paren == 0 and kind is None:
                        h = (" ".join(head) + " " + seg[:k]).strip()
                        # (`extern ""`: what a string says is blanked in the clean lines.)
                        if re.match(r"^(template\s*<|class\b|struct\b|enum\b|union\b|namespace\b|extern\s+\"\")", h):
                            kind = "def"
                        elif is_function_head(h):
                            kind = "def"
                        else:
                            kind = "stmt"
                    depth_brace += 1
                elif c == "}":
                    depth_brace -= 1
                    if depth_brace == 0 and depth_paren == 0 and kind == "def":
                        rest = seg[k + 1:].strip()
                        nxt = clean[j + 1].strip() if j + 1 < n else ""
                        if re.match(r"^\s*(template\s*<[^>]*>\s*)?(class|struct|enum|union)\b", clean[i]) \
                                and not rest.startswith(";") and nxt.startswith(";"):
                            j += 1
                        done = True
                        break
                elif c == ";" and depth_brace == 0 and depth_paren == 0:
                    if kind is None:
                        h = (" ".join(head) + " " + seg[:k]).strip()
                        kind = "def" if re.match(r"^(using\s+namespace|template\s*<|class\s+\w+\s*$|struct\s+\w+\s*$|typedef\b|extern\s+\"\")", h) else "stmt"
                    done = True
                    break
            if not done:
                head.append(seg)
                j += 1
        j = min(j, n - 1)
        kind = kind or "stmt"
        text = "\n".join(clean[i:j + 1]).strip()
        if kind == "stmt" and (is_namespace_declaration(text) or re.match(r"^(using\s+\w+\s*=|typedef\b)", text)):
            kind = "def"
        chunks.append((kind, i, j))
        i = j + 1
    merged = []
    for c in chunks:
        if merged and c[0] == "stmt" and merged[-1][0] == "stmt":
            merged[-1] = ("stmt", merged[-1][1], c[2])
        else:
            merged.append(c)
    return merged


# --------------------------------------------------------------------------
# Declarations

DECL = re.compile(r"^(?P<pre>(?:\[\[\w+\]\]\s*)?(?:(?:virtual|static|inline|explicit|constexpr|friend)\s+)*)"
                  r"(?P<ret>(?:const\s+)?(?:unsigned\s+|signed\s+|long\s+)*[\w:]+(?:\s*<.*>)?"
                  r"(?:\s*(?:const\b|[\*&]))*\s+(?:const\s*[\*&]+\s*)?|(?:const\s+)?[\w:]+(?:\s*<.*>)?[\*&]+\s*)?"
                  r"(?P<name>~?\w+)\s*\((?P<params>.*)\)\s*(?P<cv>const)?\s*(?:noexcept)?\s*"
                  r"(?:override|final|\s)*(?:=\s*(?:0|default|delete))?\s*$", re.S)
FIELD = re.compile(r"^(?:static\s+|inline\s+|constexpr\s+|mutable\s+)*(?:const\s+)?(?:unsigned\s+|signed\s+|long\s+)*"
                   r"[\w:]+(?:\s*<.*>)?[\s\*&]+(?P<name>\w+)\s*(?:\[\s*\w*\s*\])?\s*(?:=.*|\{.*\})?$", re.S)


def looks_like_param(p):
    p = flatten_templates(re.sub(r"=.*$", "", p, flags=re.S)).strip()
    if p in ("", "void", "..."):
        return True
    if re.search(r"[\"']|->|^\d|\(\s*\)|^\w+\s*\(", p):
        return False
    return bool(re.match(r"^(?:const\s+)?(?:unsigned\s+|signed\s+|long\s+)*[\w:]+(?:<>)?(?:\s*(?:const\b|[\*&]))*"
                         r"(?:\s*(?:\w+|\(\s*[\*&]\s*\w*\s*\)\s*\(.*\)))?(?:\s*\[\s*\w*\s*\])?$", p))


def strip_inline_body(s):
    """`int Get() const { return x; }` -> `int Get() const`."""
    if not s.endswith("}"):
        return s
    depth = 0
    for i, c in enumerate(s):
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == "{" and depth == 0 and ")" in s[:i]:
            return s[:i].strip()
    return s


def parse_decl(stmt):
    s = strip_inline_body(stmt.rstrip(";").strip())
    s = re.sub(r"^\s*(?:public|private|protected)\s*:\s*", "", s)
    if not s or "{" in s or "->" in s.split("(")[0]:
        return None
    m = DECL.match(s)
    if not m:
        return None
    name = m.group("name")
    if name in KEYWORDS:
        return None
    ret = (m.group("ret") or "").strip()
    if ret in KEYWORDS or ret.split()[0:1] in (["return"], ["new"], ["delete"], ["else"]):
        return None
    params = split_top(m.group("params"))
    if not all(looks_like_param(p) for p in params):
        return None
    if not ret and not (name[0].isupper() or name.startswith("~")):
        return None
    if not ret and not params and not name.startswith("~"):
        return None
    if ret == "auto" and "=" in s.split("(")[0]:
        return None
    return {"name": name, "ret": ret, "pre": m.group("pre").strip(),
            "params": [re.sub(r"\s*=.*$", "", p, flags=re.S).strip() for p in params],
            "const": bool(m.group("cv")), "text": s, "ctor": not ret}


def parse_field(stmt):
    s = stmt.rstrip(";").strip()
    s = re.sub(r"^\s*(?:public|private|protected)\s*:\s*", "", s)
    head = s.split("=")[0]
    if "(" in flatten_templates(head) or s.startswith(("return", "using", "typedef", "auto ", "friend")):
        return None
    m = FIELD.match(s)
    if not m or m.group("name") in KEYWORDS:
        return None
    return {"name": m.group("name"), "text": s}


def listing_of(text, types=()):
    """(decls, fields) when every statement of `text` is a declaration,
    else None. Type definitions are skipped (they are copies). A
    constructor must name a type: `ShowAs(a, b);` is a call."""
    stmts = statements(text)
    if not stmts:
        return None
    decls, fields = [], []
    for s in stmts:
        s2 = re.sub(r"^\s*(?:public|private|protected)\s*:\s*", "", s).strip()
        if not s2:
            continue
        if re.match(r"^(?:template\s*<[^>]*>\s*)?(class|struct|enum|union)\b", s2):
            continue
        if re.match(r"^(using\s+\w+\s*=|typedef\b)", s2):
            continue    # an alias, as the class declares it
        if re.match(r"^(namespace|#|using\s+namespace)", s2):
            return None
        d = parse_decl(s2)
        if d and d["ctor"] and not d["name"].startswith("~") and d["name"] not in types:
            return None
        if d:
            decls.append(d)
            continue
        f = parse_field(s2)
        if f:
            fields.append(f)
            continue
        return None
    if not decls and not fields:
        return None
    return decls, fields


# --------------------------------------------------------------------------
# Context

GENERIC_NAMES = {
    "container", "parent", "root", "rootcontainer", "maincontainer", "panel", "content", "contentarea",
    "layoutcontainer", "sidebar", "form", "row", "column", "page", "host", "body", "toolbarcontainer",
    "header", "footer", "area", "pane",
}


def doc_classes(stem, text, index):
    """Short names of the classes the doc uses, its main one first."""
    used = {}
    for m in re.finditer(r"\b(UltraCanvas\w+|UC[A-Z]\w*|I[A-Z]\w+)\b", text):
        if m.group(1) in index.qualified:
            used[m.group(1)] = used.get(m.group(1), 0) + 1
    for m in re.finditer(r"\b(Create\w+)\s*\(", text):
        t = index.factories.get(m.group(1))
        if t:
            short = t.split("::")[-1]
            used[short] = used.get(short, 0) + 1
    main = None
    for suffix in ("", "Element", "Diagram", "DiagramElement", "Chart", "ChartElement", "Control", "View"):
        if stem + suffix in index.qualified:
            main = stem + suffix
            break
    ordered = sorted(used, key=lambda k: -used[k])
    if main is None and ordered:
        main = ordered[0]
    if main in ordered:
        ordered.remove(main)
    return ([main] if main else []) + ordered


def context_types(text, index):
    """name -> declared type, from the doc's own declarations."""
    types = {}
    for m in re.finditer(r"\b(?:auto|std::shared_ptr<\s*[\w:]+\s*>)\s*&?\s*(\w+)\s*=\s*std::make_shared<\s*([\w:]+)\s*>", text):
        types.setdefault(m.group(1), "std::shared_ptr<%s>" % m.group(2))
    for m in re.finditer(r"\bstd::shared_ptr<\s*([\w:]+)\s*>\s*&?\s*(\w+)\s*[;=({,)]", text):
        types.setdefault(m.group(2), "std::shared_ptr<%s>" % m.group(1))
    for m in re.finditer(r"\bauto\s+(\w+)\s*=\s*(?:UltraCanvas::)?(Create\w+)\s*\(", text):
        t = index.factories.get(m.group(2))
        if t:
            types.setdefault(m.group(1), "std::shared_ptr<%s>" % t)
    for m in re.finditer(r"(?:^|[;{(,]|\n)\s*(?:const\s+)?([A-Z][\w:]*)\s*([\*&]?)\s*(\w+)\s*(?=[;={(,)])", text):
        t, ptr, name = m.group(1), m.group(2), m.group(3)
        if t.split("::")[-1] in index.qualified and name not in KEYWORDS and name[0].islower():
            types.setdefault(name, t + ("*" if ptr == "*" else ""))
    return types


def guess_type(name, declared, main, index):
    if name in declared:
        return declared[name]
    low = name.lower()
    if low in GENERIC_NAMES or low.endswith(("container", "panel")):
        return "std::shared_ptr<UltraCanvasContainer>"
    if low in ("window", "mainwindow", "win", "appwindow", "parentwindow") or low.endswith("window"):
        return "std::shared_ptr<UltraCanvasWindow>"
    if low in ("ctx", "context", "rendercontext", "rc", "g", "renderer"):
        return "IRenderContext*"
    if low in ("event", "e", "ev", "evt"):
        return "UCEvent"
    if low in ("app", "application"):
        return "UltraCanvasApplication*"
    words = re.findall(r"[A-Z]?[a-z0-9]+|[A-Z]+(?![a-z])", name)
    if words:
        last = words[-1].capitalize()
        for cand in ("UltraCanvas" + last, "UltraCanvas" + last + "Element"):
            if cand in index.qualified:
                return "std::shared_ptr<%s>" % cand
    if main:
        stem = main.replace("UltraCanvas", "").replace("Element", "").lower()
        generic = {"element", "widget", "control", "chart", "diagram", "view", "plot", "gauge", "graph",
                   "viewer", "editor", "surface", "item", "instance"}
        if stem and (low == stem or low.endswith(stem) or low in generic or low.startswith("my")):
            return "std::shared_ptr<%s>" % main
    return None


# --------------------------------------------------------------------------
# Compiling

ERR = re.compile(r"^(?P<file>[^:\n]+):(?P<line>\d+):(?P<col>\d+): (?P<kind>error|fatal error|note): (?P<msg>.*)$")


def run_clang(clang, flags, pch_header, source, work, tag, doc=None):
    """Errors as (file, line, message). An error inside a header that a
    doc line caused (a template instantiated from it) is put on that line."""
    path = work / ("%s.cpp" % tag)
    path.write_text(source, encoding="utf-8")
    cmd = [clang] + flags + ["-include-pch", str(pch_header) + ".pch", "-fsyntax-only", str(path)]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if "has been modified since the precompiled header" in proc.stderr:
        raise RuntimeError("a header changed while the docs were being checked; run again")
    errors = []
    for line in proc.stderr.splitlines():
        m = ERR.match(line)
        if not m:
            continue
        f, n, msg = m.group("file"), int(m.group("line")), m.group("msg")
        if m.group("kind") != "note":
            errors.append([f, n, msg])
        elif doc and errors and errors[-1][0] not in (doc, GEN) and f == doc:
            errors[-1][0], errors[-1][1] = f, n
    return [tuple(e) for e in errors]


_header_ok = {}
_header_lock = threading.Lock()


def header_compiles(path, clang, flags, pch_header):
    """Whether a header outside the shared one compiles here (a plugin's
    header may need a library this machine lacks)."""
    key = (str(path), str(pch_header))
    with _header_lock:
        if key in _header_ok:
            return _header_ok[key]
    proc = subprocess.run([clang] + flags + ["-include-pch", str(pch_header) + ".pch", "-fsyntax-only",
                           "-x", "c++", "-include", str(path), os.devnull], capture_output=True, text=True)
    if "has been modified since the precompiled header" in proc.stderr:
        raise RuntimeError("a header changed while the docs were being checked; run again")
    first = next((l for l in proc.stderr.splitlines() if ": error:" in l or "fatal error" in l), "")
    result = (proc.returncode == 0, first)
    with _header_lock:
        _header_ok[key] = result
    return result


class Doc:
    def __init__(self, path, index, args, flags, pch):
        self.path = path
        self.rel = str(path.relative_to(ROOT)) if ROOT in path.parents else str(path)
        self.index = index
        self.args = args
        self.flags = flags
        self.report_flags = report_flags(flags)
        self.design = bool(DESIGN_DOC.search(Path(path).name))
        self.pch = pch
        self.work = args.work / "docs"
        self.work.mkdir(parents=True, exist_ok=True)
        self.tag = re.sub(r"\W", "_", path.stem) + "_" + hashlib.sha1(str(path).encode()).hexdigest()[:6]
        self.is_header = path.suffix == ".h"
        self.problems = []
        if self.is_header:
            # The text the checks search: the declarations as a doc's
            # comment would hold them, and the examples.
            self.lines, self.blocks, decls, self.problems = read_header_examples(path)
            self.text = "<!-- doc-check:\n%s\n-->\n" % "\n".join(decls)
            self.text += "\n".join("\n".join(b.lines) for b in self.blocks)
        else:
            self.lines, self.blocks = read_blocks(path)
            self.text = "\n".join(self.lines)
        self.classes = doc_classes(path.stem.replace("Examples", ""), self.text, index)
        self.findings = []
        self.notes = []
        self.context_left = {}
        self.gen_map = {}
        self.gen_next = 1

    def extra_includes(self):
        """Headers outside the shared one that the checks need: the doc's
        own includes, and where the types it uses or copies are defined."""
        paths = [self.path.resolve()] if self.is_header else []     # a plugin's header
        for b in self.blocks:
            for kind, i, j in b.chunks:
                m = re.match(r'\s*#\s*include\s*"([^"]+)"', b.lines[i]) if kind == "pp" else None
                if m:
                    for d in INCLUDE_DIRS:
                        if (d / m.group(1)).exists():
                            paths.append((d / m.group(1)).resolve())
                            break
        qs = [q for short in self.classes[:12] for q in self.index.qualify(short)[:2]]
        qs += [q for _, cq, _, _ in self.copies for q in cq[:2]]
        qs += [q for _, _, _, owner in self.items for q in (owner or [])]
        for q in qs:
            p = self.index.defined_in.get(q)
            if p is not None:
                paths.append(p.resolve())
        out = []
        for p in paths:
            if INCLUDE in p.parents:
                continue        # in the shared header already
            line = '#include "%s"' % p
            if line in out:
                continue
            ok, why = header_compiles(p, self.args.clang, self.flags, self.pch)
            if not ok:
                self.notes.append("not checked against %s, which does not compile here: %s"
                                  % (p.relative_to(ROOT), why.split("error: ")[-1]))
                continue
            out.append(line)
        return out

    def gen(self, what):
        n = self.gen_next
        self.gen_next += 1
        self.gen_map[n] = what
        return '#line %d "%s"' % (n, GEN)

    def add(self, line, msg):
        # A snippet is compiled in a namespace of its own (__dc_b<n>), which
        # clang names when a snippet misuses a name an earlier one declared.
        self.findings.append((line, re.sub(r"__dc_b\d+::", "", msg)))

    # -- the parts of each block --------------------------------------------

    def split(self):
        """Per block: chunks to compile, listing declarations, type copies."""
        self.items = []         # listing entries: (doc line, decl, is_field, owner_q or None)
        self.copies = []        # (doc line of the body, qualified names, kind, body text)
        for b in self.blocks:
            clean = clean_lines(b.lines)
            b.clean = clean
            b.chunks = []
            for kind, i, j in chunk_block(clean):
                text = "\n".join(clean[i:j + 1])
                if kind == "def":
                    copy = self.type_copy(b, i, j, text)
                    if copy:
                        continue
                    m = re.match(r"^\s*namespace\s+([\w:]+)\s*\{", text)
                    if m and not self.has_bodies(text):
                        # A header outline: its types are copies, its
                        # declarations a listing.
                        inner = text[text.find("{") + 1:text.rfind("}")]
                        offset = text[:text.find("{") + 1].count("\n")
                        ns = [x for x in m.group(1).split("::") if x != "UltraCanvas"]
                        self.outline(b, i + offset, inner, ns)
                        continue
                b.chunks.append((kind, i, j))
            # A block of only declarations is a listing; a function with a
            # body is example code, even when it is all the block holds.
            code = [(k, i, j) for k, i, j in b.chunks if k != "pp"]
            defines = any(k == "def" and "{" in body and is_function_head(body.split("{")[0])
                          and not is_member_head(body.split("{")[0])
                          for k, i, j in code
                          for body in ["\n".join(clean[i:j + 1])])
            if code and not defines:
                text = "\n".join("\n".join(clean[i:j + 1]) for k, i, j in code)
                listing = listing_of(text, self.index.qualified)
                if listing and listing[0]:
                    self.listing(b, code[0][1], text, listing, None)
                    b.chunks = [c for c in b.chunks if c[0] == "pp"]
                elif listing:
                    # Only fields: a listing of a class's members, or local
                    # variables of an example. It stays code, and its names
                    # are checked as members; check_listing keeps the
                    # verdict only when most of them are members.
                    for f in listing[1]:
                        f["tentative"] = b.index
                    self.listing(b, code[0][1], text, listing, None)

    @staticmethod
    def has_bodies(text):
        for s in statements(text[text.find("{") + 1:text.rfind("}")]):
            if s.endswith("}") and is_function_head(s[:s.find("{")]):
                return True
            if re.match(r"^\s*namespace\b", s) and Doc.has_bodies(s):
                return True
        return False

    def outline(self, b, first, inner, ns=()):
        for s in statements(inner):
            m = re.match(r"^\s*namespace\s+([\w:]+)", s)
            if m:
                inner_ns = list(ns) + [x for x in m.group(1).split("::") if x != "UltraCanvas"]
                self.outline(b, first + inner[:inner.find(s)].count("\n"), s[s.find("{") + 1:s.rfind("}")], inner_ns)
                continue
            m = re.match(r"^\s*(?:template\s*<[^>]*>\s*)?(class|struct|enum\s+class|enum|union)\s+(\w+)", s)
            line = first + inner[:inner.find(s.split("\n")[0])].count("\n")
            if m:
                self.copy_of(b, line, m.group(2), m.group(1), s)
                continue
            listing = listing_of(s, self.index.qualified)
            if listing and listing[0]:
                # The namespace the listing is written in, inside UltraCanvas
                # unless the headers have it at the top (PixelFX::Colour).
                written = "::".join(ns)
                inside = "::".join(["UltraCanvas"] + [n for n in ns if n != "UltraCanvas"])
                top = written and inside not in self.index.namespaces and written in self.index.namespaces
                for d in listing[0] + listing[1]:
                    d["ns"] = written if top else inside
                    # Written in no namespace: a free function of it may be
                    # the global namespace's as well as UltraCanvas'.
                    d["global_too"] = not written
                self.listing(b, line, s, listing, None)

    def type_copy(self, b, i, j, text):
        m = re.match(r"^\s*(?:template\s*<[^>]*>\s*)?(class|struct|enum\s+class|enum|union)\s+(\w+)\b[^;{]*\{", text)
        if not m or m.group(2) not in self.index.qualified:
            return False
        self.copy_of(b, i, m.group(2), m.group(1), text)
        return True

    def copy_of(self, b, line_in_block, name, kind, text):
        qs = self.index.qualify(name)
        if not qs or "{" not in text:
            return
        body = text[text.find("{") + 1:text.rfind("}")]
        first = b.first + line_in_block + text[:text.find("{")].count("\n")
        self.copies.append((first, qs, kind, body))

    def listing(self, b, line_in_block, text, listing, owner):
        decls, fields = listing
        for d in decls + fields:
            k = text.find(d["text"].split("\n")[0].strip()[:40])
            line = b.first + line_in_block + (text[:k].count("\n") if k >= 0 else 0)
            self.items.append((line, d, d in fields, owner))

    # -- the checks -----------------------------------------------------------

    def check(self):
        self.split()
        self.includes = self.extra_includes()
        self.check_includes()
        self.check_examples()
        self.check_copies()
        self.check_listing()
        if not self.is_header:
            self.check_prose()      # a header's prose is its own business
        self.findings += self.problems
        self.findings = sorted(set(self.findings))
        return {"doc": self.rel, "blocks": len(self.blocks), "findings": self.findings, "notes": self.notes,
                "context": {k: sorted(set(v)) for k, v in self.context_left.items()}}

    def check_includes(self):
        for b in self.blocks:
            for kind, i, j in b.chunks:
                if kind != "pp":
                    continue
                m = re.match(r'\s*#\s*include\s*"([^"]+)"', b.lines[i])
                if m and not any((d / m.group(1)).exists() for d in INCLUDE_DIRS):
                    self.add(b.first + i, 'header "%s" does not exist' % m.group(1))

    @staticmethod
    def pp_in_place(b):
        """The block's #if / #define chunks, compiled where they stand - when
        its #if and #endif pair up; a fragment of a conditional is left out."""
        keep, depth = set(), 0
        for kind, i, j in b.chunks:
            m = PP_IN_PLACE.match(b.lines[i]) if kind == "pp" else None
            if not m:
                continue
            if m.group(1) in ("if", "ifdef", "ifndef"):
                depth += 1
            elif m.group(1) == "endif":
                depth -= 1
            elif m.group(1) not in ("define", "undef") and depth == 0:
                return set()
            if depth < 0:
                return set()
            keep.add((kind, i, j))
        return keep if depth == 0 else set()

    def emit_examples(self, assumed, macros=()):
        self.gen_map = {}
        self.gen_next = 1
        out = list(self.includes)
        for macro in macros:
            out.append(self.gen(("assumed", macro)))
            out.append(macro)
        for b in self.blocks:
            for kind, i, j in b.chunks:
                m = re.match(r"\s*#\s*include\s*(<[^>]+>|\"[^\"]+\")", b.lines[i]) if kind == "pp" else None
                if m:
                    out += ["#if __has_include(%s)" % m.group(1), "#include %s" % m.group(1), "#endif"]
        for b in self.blocks:
            code = [c for c in b.chunks if c[0] != "pp"]
            if not code:
                continue
            out.append(self.gen(None))
            out.append("namespace __dc_b%d {" % b.index)
            out.append("using namespace ::UltraCanvas;")      # what an app has
            for k, name in sorted(b.uses):
                out.append("using __dc_b%d::%s;" % (k, name))
            for decl in assumed:
                out.append(self.gen(("assumed", decl)))
                out.append(decl)
            for name, t in sorted(b.context.items()):
                out.append(self.gen(("context", b.index, name)))
                out.append("extern %s %s;" % (t, name))
            pp = self.pp_in_place(b)
            outside = []
            for kind, i, j in b.chunks:
                if kind == "def" or (kind, i, j) in pp:
                    ns = self.framework_member_namespace(b, i, j) if kind == "def" else None
                    if ns:
                        outside.append((ns, i, j))
                        continue
                    out.append('#line %d "%s"' % (b.first + i, self.rel))
                    out.extend(b.lines[i:j + 1])
            if any(kind == "stmt" for kind, i, j in code):
                # A context name is a local of the statements, unless a
                # [this] lambda uses it: then it is what it would be in the
                # application, a member.
                out.append(self.gen(None))
                out.append("struct __Run {")
                for name, t in sorted(b.context.items()):
                    if name in b.members:
                        out.append(self.gen(("context", b.index, name)))
                        out.append("%s& %s = *static_cast<%s*>(nullptr);" % (t, name, t))
                out.append(self.gen(None))
                out.append("auto __run() {")
                for name, t in sorted(b.context.items()):
                    if name not in b.members:
                        out.append(self.gen(("context", b.index, name)))
                        out.append("%s& %s = *static_cast<%s*>(nullptr);" % (t, name, t))
                for kind, i, j in b.chunks:
                    if kind == "stmt" or (kind, i, j) in pp:
                        out.append('#line %d "%s"' % (b.first + i, self.rel))
                        out.extend(b.lines[i:j + 1])
                out.append(self.gen(None))
                out.append("} };")
            out.append(self.gen(None))
            out.append("}")
            for ns, i, j in outside:
                out.append(self.gen(None))
                out.append("namespace %s {" % ns)
                out.append('#line %d "%s"' % (b.first + i, self.rel))
                out.extend(b.lines[i:j + 1])
                out.append(self.gen(None))
                out.append("}")
        return "\n".join(out) + "\n"

    def framework_member_namespace(self, b, i, j):
        """The namespace of the header class whose member a definition
        defines out of line (`void UltraCanvasUIElement::Render(...) {`), or
        None. Such a definition shows the framework's own code; it cannot be
        written inside the block's namespace, only in the class's. A class
        the doc defines itself stays where it is."""
        head = "\n".join(b.clean[i:j + 1]).split("{")[0].strip()
        m = re.match(r"^[^()]*?\b(\w+)::~?\w+\s*\(", head)
        if not m:
            return None
        owner = m.group(1)
        if re.search(r"\b(class|struct)\s+%s\b" % re.escape(owner), self.text):
            return None
        qs = [q for q in self.index.qualified.get(owner, ()) if q.startswith("UltraCanvas::")]
        if not qs:
            return None
        return sorted(qs, key=lambda q: q.count("::"))[0].rsplit("::", 1)[0]

    @staticmethod
    def misread_names(b, line):
        """The names compared with `<` on a line with an error and the three
        before it, in the same chunk. C++20 reads an undeclared name before
        `<` as a template's (`globalIdx < static_cast<int>(n)`), so clang
        reports the parse error that follows ("expected '>'") and never the
        name: these are the names it may have meant."""
        for kind, i, j in b.chunks:
            if kind == "pp" or not b.first + i <= line <= b.first + j:
                continue
            k = line - b.first
            text = "\n".join(b.clean[max(i, k - 3):k + 1])
            names = re.findall(r"(?<![\w.:>~])([A-Za-z_]\w*)\s*<(?![<=])", text)
            return list(dict.fromkeys(n for n in names if n not in KEYWORDS and not n.endswith("_cast")))
        return []

    def check_examples(self):
        declared = context_types("\n".join("\n".join(b.clean) for b in self.blocks), self.index)
        main = self.classes[0] if self.classes else None
        assumed = []
        macros = []
        for m in DOC_CHECK.finditer(self.text):
            lines = m.group(1).splitlines()
            macros += [l.strip() for l in lines if l.strip().startswith("#")]
            for st in statements("\n".join(l for l in lines if not l.strip().startswith("#"))):
                # A type (`struct Message { ... };`) is declared as written;
                # only `Type name;` gives a variable.
                is_type = re.match(r"^\s*(struct|class|enum|union|using|typedef|template|namespace)\b", st)
                f = parse_field(st) if "(" not in st and not is_type else None
                if f:
                    body = st.rstrip(";").strip()
                    declared[f["name"]] = body[:body.rfind(f["name"])].strip()
                else:
                    assumed.append(st if st.endswith(";") else st + ";")
        errors = []
        for _ in range(5):
            if not any(c[0] != "pp" for b in self.blocks for c in b.chunks):
                return
            errors = run_clang(self.args.clang, self.flags, self.pch, self.emit_examples(assumed, macros),
                               self.work, self.tag + "_ex", self.rel)
            changed = False
            grew = set()        # blocks given a `using` in this pass
            doubtful = []       # context names that failed with no way out
            for f, line, msg in errors:
                if f == GEN:
                    what = self.gen_map.get(line)
                    other = re.search(r"did you mean '__dc_b(\d+)::(\w+)'", msg)
                    if what and what[0] == "context" and other:
                        b = self.blocks[what[1]]
                        key = (int(other.group(1)), other.group(2))
                        if key[0] < b.index and key not in b.uses:
                            b.uses.add(key)
                            grew.add(b.index)
                            changed = True
                            continue
                    if what and what[0] == "context":
                        doubtful.append(what)
                    continue
                other = re.search(r"did you mean '__dc_b(\d+)::(\w+)'", msg)
                if other and f == self.rel:
                    b = next((b for b in self.blocks if b.first <= line <= b.last()), None)
                    key = (int(other.group(1)), other.group(2))
                    if b is not None and key[0] < b.index and key not in b.uses:
                        b.uses.add(key)
                        grew.add(b.index)
                        changed = True
                    continue
                if f != self.rel:
                    continue
                b = next((b for b in self.blocks if b.first <= line <= b.last()), None)
                if b is None:
                    continue
                m = re.match(r"variable '(\w+)' cannot be implicitly captured in a lambda", msg)
                if m:
                    if m.group(1) in b.context and m.group(1) not in b.members:
                        b.members.add(m.group(1))
                        changed = True
                    continue
                m = re.match(r"use of undeclared identifier '(\w+)'", msg)
                if m:
                    names = [m.group(1)]
                else:
                    names = [n for n in self.misread_names(b, line) if n in declared]
                for name in names:
                    if not (name[0].islower() or name[0] == "_"):
                        continue
                    if name in b.context or name in b.bad_context:
                        continue
                    t = guess_type(name, declared, main, self.index)
                    if t:
                        b.context[name] = t
                        changed = True
            # A name fails on two generated lines, and clang may suggest the
            # other block's type on one of them only: a block that got a
            # `using` in this pass is compiled again before a name of it is
            # given up.
            for what in doubtful:
                b = self.blocks[what[1]]
                if b.index not in grew and what[2] in b.context:
                    del b.context[what[2]]
                    b.bad_context.add(what[2])
                    changed = True
            if not changed:
                break
        if errors:
            # What is reported is a pass without spell-checking: the names are
            # resolved now, and a name still missing is to be one finding, not
            # the chain clang's near-miss would fail with on the lines below.
            errors = run_clang(self.args.clang, self.report_flags, self.pch,
                               self.emit_examples(assumed, macros), self.work, self.tag + "_ex", self.rel)
        for f, line, msg in errors:
            if f == GEN:
                what = self.gen_map.get(line)
                if what and what[0] == "assumed":
                    self.add(0, "doc-check declaration `%s`: %s" % (what[1], msg))
                continue
            if f != self.rel:
                self.add(0, "%s:%d: %s" % (f, line, msg))
                continue
            m = re.match(r"use of undeclared identifier '(\w+)'", msg)
            if m and (m.group(1)[0].islower() or m.group(1)[0] == "_"):
                self.context_left.setdefault(m.group(1), []).append(line)
                continue
            if msg.startswith("redefinition of") or "redeclaration of" in msg:
                continue
            # A type a component doc names and no header has is the reader's
            # own (a model, a handler), unless its name says framework. A
            # design document is held to its proposed types: one it names and
            # does not declare is what the proposal still waits for.
            m = re.match(r"unknown type name '(\w+)'$", msg)
            if m and m.group(1) not in self.index.types and not m.group(1).startswith(("UltraCanvas", "UC")) \
                    and not self.design:
                self.context_left.setdefault(m.group(1), []).append(line)
                continue
            self.add(line, msg)

    def check_copies(self):
        """Fields and enumerators of a type copy must exist in the real type;
        its functions go to the listing check with the type as owner.

        A short name can name more than one type (BlendMode is a render
        context enum, a PixelFX one and a VectorStorage one), so a copy is
        checked against each of them and judged by the one it matches best:
        the fewest missing members, ties going to namespace UltraCanvas."""
        src = self.includes + ["namespace __dc_c {", "using namespace ::UltraCanvas;"]
        where = {}          # n -> (copy index, candidate, doc line, member)
        members = {}        # copy index -> [(doc line, member name)]
        n = 0
        for c, (first, qs, kind, body) in enumerate(self.copies):
            found = []
            if kind.startswith("enum"):
                for e in split_top(body):
                    e = e.split("=")[0].strip()
                    if re.match(r"^\w+$", e):
                        found.append((first + body[:body.find(e)].count("\n"), e, "enum"))
            else:
                for st in statements(body):
                    st0 = re.sub(r"^\s*(?:public|private|protected)\s*:\s*", "", st).strip()
                    if not st0 or re.match(r"^(?:template\s*<[^>]*>\s*)?(class|struct|enum|union|using|typedef|friend)\b", st0):
                        continue
                    line = first + body[:body.find(st0.split("\n")[0])].count("\n")
                    d = parse_decl(st0)
                    if d:
                        if d["name"].startswith("~"):
                            continue
                        self.items.append((line, d, False, qs))
                        continue
                    f = parse_field(st0)
                    if not f:
                        continue
                    more = [re.split(r"[={]", part)[0].strip() for part in split_top(st0)[1:]]
                    for fname in [f["name"]] + [x for x in more if re.match(r"^[A-Za-z_]\w*$", x)]:
                        found.append((line, fname, "field"))
            members[c] = [(line, name) for line, name, _ in found]
            for q in qs[:4]:
                for line, name, how in found:
                    n += 1
                    where[n] = (c, q, line, name)
                    src.append('#line %d "%s"' % (n, GEN))
                    if how == "enum":
                        src.append("inline void __c%d() { (void)::%s::%s; }" % (n, q, name))
                    else:
                        src.append("inline void __c%d() { (void)sizeof(&::%s::%s); }" % (n, q, name))
        src.append("}")
        if not where:
            return
        errors = run_clang(self.args.clang, self.report_flags, self.pch, "\n".join(src) + "\n", self.work,
                           self.tag + "_c")
        failures = {}       # (copy index, candidate) -> [(doc line, member, message)]
        for f, line, msg in errors:
            if f == GEN and line in where and "protected" not in msg and "private" not in msg \
                    and "overloaded" not in msg and "non-static" not in msg:
                c, q, doc_line, name = where[line]
                failures.setdefault((c, q), []).append((doc_line, name, msg))
        for c, (first, qs, kind, body) in enumerate(self.copies):
            if not members.get(c):
                continue
            tried = qs[:4]
            best = min(tried, key=lambda q: (len(failures.get((c, q), [])),
                                             not q.startswith("UltraCanvas::"), tried.index(q)))
            for doc_line, name, msg in failures.get((c, best), []):
                what = "%s::%s" % (best, name)
                self.add(doc_line, "'%s' does not exist (%s)" % (what.split("::", 1)[-1] if what.startswith("UltraCanvas::") else what, msg))

    def namespace_of(self, q):
        parts = q.split("::")
        for k in range(len(parts) - 1, 0, -1):
            cand = "::".join(parts[:k])
            if cand in self.index.namespaces:
                return cand
        return "UltraCanvas"

    def candidates(self):
        out = []
        for short in self.classes[:12]:
            out.extend(self.index.qualify(short)[:2])
        return out

    def check_listing(self):
        if not self.items:
            return
        cands = self.candidates()
        # Stage 1: whose member is it (or a free function)?
        src = self.includes + ["namespace __dc_m {", "using namespace ::UltraCanvas;"]
        where = {}
        n = 0
        for k, (line, d, is_field, owner) in enumerate(self.items):
            if d.get("ctor") and d["name"] in self.index.qualified and not owner:
                continue
            for q in (owner or cands):
                if d.get("ctor") and q.split("::")[-1] == d["name"]:
                    continue
                n += 1
                where[n] = (k, q)
                src.append('#line %d "%s"' % (n, GEN))
                src.append("inline void __m%d() { (void)sizeof(&::%s::%s); }" % (n, q, d["name"]))
            if not owner:
                n += 1
                where[n] = (k, None)
                src.append('#line %d "%s"' % (n, GEN))
                src.append("using ::%s::%s;" % (d.get("ns", "UltraCanvas"), d["name"]))
                # (A block that is all declarations names no namespace at
                # all - no "ns" - and is as much the global one's.)
                if d.get("global_too", "ns" not in d):
                    n += 1
                    where[n] = (k, GLOBAL_NS)
                    src.append('#line %d "%s"' % (n, GEN))
                    src.append("using ::%s;" % d["name"])
        src.append("}")
        errors = run_clang(self.args.clang, self.report_flags, self.pch, "\n".join(src) + "\n", self.work,
                           self.tag + "_m")
        bad = {}
        for f, line, msg in errors:
            if f != GEN:
                continue
            if any(s in msg for s in ("overloaded function", "protected member", "unexpected type name",
                                      "non-static member", "bit-field", "unresolved overloaded")):
                continue
            bad.setdefault(line, msg)
        owners = {}
        private = {}
        for num, (k, q) in where.items():
            if num in bad:
                if "private member" in bad[num]:
                    private[k] = q
                continue
            owners.setdefault(k, []).append(q)
        sig = []
        pending = {}        # tentative block -> findings held back
        members = {}        # tentative block -> [names that are members, names in all]
        for k, (line, d, is_field, owner) in enumerate(self.items):
            group = d.get("tentative")
            if group is not None:
                counts = members.setdefault(group, [0, 0])
                counts[1] += 1
                if k in owners:
                    counts[0] += 1
                else:
                    names = ", ".join(q.split("::")[-1] for q in cands[:4]) or "the doc's classes"
                    pending.setdefault(group, []).append(
                        (line, "'%s' is not a member of %s" % (d["name"], names)))
                continue
            ctor_of = None
            if d.get("ctor"):
                for q in (owner or self.index.qualify(d["name"])):
                    if q.split("::")[-1] == d["name"]:
                        ctor_of = q
                        break
            if ctor_of:
                sig.append((k, ctor_of, "ctor"))
                continue
            if k not in owners:
                main_q = self.index.qualify(self.classes[0])[:2] if self.classes else []
                if k in private and (owner or private[k] in main_q):
                    if not owner:
                        self.add(line, "'%s' is a private member of %s" % (d["name"], private[k]))
                else:
                    names = ", ".join(q.split("::")[-1] for q in (owner or cands)[:4]) or "the doc's classes"
                    self.add(line, "'%s' is not a member of %s%s" % (d["name"], names, "" if owner else ", nor a free function"))
                continue
            if not is_field:
                for q in owners[k]:
                    sig.append((k, q, "fn"))
        for group, (hits, total) in members.items():
            if hits * 2 >= total:
                for finding in pending.get(group, []):
                    self.add(*finding)
        # Stage 2: the signature, written inside the owner (a class derived
        # from it, in its namespace), so that the doc's unqualified types
        # resolve as they do in the header.
        src = self.includes + [
            "template<class C, class F> struct __dc_ctor;",
            "template<class C, class... A> struct __dc_ctor<C, void(A...)> "
            "{ static constexpr bool value = std::is_constructible_v<C, A...>; };"]
        where = {}
        n = 0
        for k, q, what in sig:
            line, d, _, _ = self.items[k]
            if "template" in d["text"] or any("..." in p or "auto" in p.split() for p in d["params"]):
                continue
            params = ", ".join(d["params"])
            ret = d["ret"]
            cv = " const" if d["const"] else ""
            if q is None:
                checks = ["static_cast<%s (*)(%s)>(&::%s::%s)" % (ret, params, d.get("ns", "UltraCanvas"), d["name"])]
            elif q == GLOBAL_NS:
                checks = ["static_cast<%s (*)(%s)>(&::%s)" % (ret, params, d["name"])]
            elif what == "ctor":
                # `= delete` says the class cannot be made that way.
                deleted = re.search(r"=\s*delete\s*$", d["text"])
                checks = ["%s__dc_ctor<::%s, void(%s)>::value" % ("!" if deleted else "", q, params)]
            else:
                checks = ["static_cast<%s (::%s::*)(%s)%s>(&::%s::%s)" % (ret, q, params, cv, q, d["name"])]
                if "static" in d["pre"] or not d["const"]:
                    checks.append("static_cast<%s (*)(%s)>(&::%s::%s)" % (ret, params, q, d["name"]))
            ns = self.namespace_of(q) if q else GLOBAL_NS if q == GLOBAL_NS else d.get("ns", "UltraCanvas")
            for check in checks:
                n += 1
                where[n] = (k, q)
                src.append('#line %d "%s"' % (n, GEN))
                if what == "ctor":
                    body = "static_assert(%s);" % check
                else:
                    body = "static void __f() { (void)%s; }" % check
                if q and not self.index.is_final(q):
                    # &__dc_sN::f, not &Q::f: a protected member is reachable
                    # from the derived class, and has the same type.
                    body = body.replace("(&::%s::%s)" % (q, d["name"]), "(&__dc_s%d::%s)" % (n, d["name"]))
                    src.append("namespace %s { struct __dc_s%d : ::%s { %s }; }" % (ns, n, q, body))
                elif what == "ctor":
                    src.append("namespace %s { %s }" % (ns, body))
                elif ns == GLOBAL_NS:
                    src.append("struct __dc_s%d { %s };" % (n, body))
                else:
                    src.append("namespace %s { struct __dc_s%d { %s }; }" % (ns, n, body))
        if n == 0:
            return
        errors = run_clang(self.args.clang, self.report_flags, self.pch, "\n".join(src) + "\n", self.work,
                           self.tag + "_s")
        failed = {line for f, line, msg in errors if f == GEN}
        ok, tried = set(), {}
        for num, (k, q) in where.items():
            tried.setdefault(k, []).append(q)
            if num not in failed:
                ok.add(k)
        for k, qs in tried.items():
            if k in ok:
                continue
            line, d, _, _ = self.items[k]
            owner_q = next((q for q in qs if q), None)
            name = d["name"]
            decls = self.index.header_lines(name, owner_q)[:3]
            hint = (" - the header has: " + " | ".join(x.split(": ", 1)[1] for x in decls)) if decls else ""
            self.add(line, "signature differs: `%s`%s" % (" ".join(d["text"].split()), hint))

    def check_prose(self):
        """`Name(` in backticks outside code must be a function somewhere: in
        the headers, in a header the doc includes, or in its doc-check comment."""
        own = set()
        for m in DOC_CHECK.finditer(self.text):
            own |= set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", m.group(1)))
        for line in self.includes:
            path = Path(line.split('"')[1])
            if path not in self.index.text:
                try:
                    code = "\n".join(clean_lines(path.read_text(encoding="utf-8", errors="replace").splitlines()))
                except OSError:
                    continue
                own |= set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", code))
        fence = False
        for i, line in enumerate(self.lines, 1):
            if re.match(r"^\s*```", line):
                fence = not fence
                continue
            if fence:
                continue
            for span in re.findall(r"`([^`]+)`", line):
                for m in re.finditer(r"(?:->|\.|::|^|\s)([A-Z]\w+)\(", span):
                    name = m.group(1)
                    if name not in self.index.functions and name not in self.index.types and name not in own:
                        self.add(i, "prose names `%s(`, which no header declares" % name)


BASELINE = ROOT / "scripts" / "doc_examples_baseline.txt"
# A design document: a Proposal, Plan or Investigation describes an API that
# is not written yet, so its code cannot compile until it is.
DESIGN_DOC = re.compile(r"Proposal|Plan|Investigation")
BASELINE_HEADER = """\
# Findings of scripts/check_doc_examples.py --all that the CI check
# (.github/workflows/doc-examples.yml) lets through, so it can block *new*
# ones. Each line is <doc>::<message>; a message that occurs twice in a doc
# is listed twice.
#
# Every component doc passes: all the findings the check started with were
# fixed by 2026-10-08, and a component doc must not reappear here - fix the
# doc, or declare what its snippets assume in a <!-- doc-check: ... -->
# comment.
#
# What is listed is the design documents (a name with Proposal, Plan or
# Investigation in it): their code is of APIs not written yet, so it cannot
# compile until it is. The entries are the record of what each proposal
# still waits for. When an API is written, its entries stop being found and
# the strict run fails until the file is rewritten, in the same change:
#     python3 scripts/check_doc_examples.py --all --update-baseline
# or, for the docs changed, with the others' entries kept:
#     python3 scripts/check_doc_examples.py --update-baseline <doc>...
# Those are the only ways to write this file: each doc's entries end in a
# line that signs them, and a block edited by hand fails the strict run
# naming the doc to regenerate. One signature per doc, not per file, so a
# merge that brings another doc's rewritten block from main stays valid.
"""
SIGNATURE_PREFIX = "# signature "


# The module docs (Docs/Modules/<Name>/*.md) --all checks along with the
# component docs. A module joins once its examples compile: its findings are
# mistakes in a description of an API that exists, not a design document's
# unwritten one, so they are fixed, never baselined. The FileLoader README had
# eight broken examples for months because nothing compiled it, and UltraNet's
# six (an SSH key assigned as text among them, which no reader could build).
# UltraNet's README there is the mirror of UltraNet/README.md
# (scripts/generate_llms_txt.py): a finding in it is fixed in that file.
# UltraCrypt's listed twelve functions and constructors as the headers do
# not have them - a comparison with one size where there are two, a hasher
# with options it does not take.
CHECKED_MODULE_DOCS = ["AudioFX", "FileLoader", "UltraCrypt", "UltraIM", "UltraLocalisation", "UltraMessage", "UltraNet", "UltraSite"]

# Checked as well (since 2026-12-27; its README's first example called three
# functions of the reader's without declaring them). On a line of its own:
# two pull requests that each add a module to the list above meet on its one
# line. The docs are sorted before they are checked.
CHECKED_MODULE_DOCS.append("UltraRTC")

def component_docs():
    """Every doc --all checks: Docs/UltraCanvas/*.md but the changelog, and
    the docs of the modules in CHECKED_MODULE_DOCS. The design documents are
    in, with their findings baselined; the changelog is a record of what
    shipped, not a description of an API."""
    docs = [p for p in (ROOT / "Docs" / "UltraCanvas").glob("*.md")
            if p.name != "CHANGELOG.md"]
    for module in CHECKED_MODULE_DOCS:
        docs += (ROOT / "Docs" / "Modules" / module).glob("*.md")
    return sorted(docs)


# clang names a type in its own words: clang 18 writes `'SurfaceLegendMode'`
# where clang 14 writes `'UltraCanvas::SurfaceLegendMode'`, and a baseline
# written by one would fail under the other. The namespace is dropped from
# the key, so the file reads the same whichever clang the runner has.
NAMESPACE_IN_MESSAGE = re.compile(r"\bUltraCanvas::")


def finding_key(doc, message):
    rel = Path(doc)
    if rel.is_absolute() and ROOT in rel.parents:
        rel = rel.relative_to(ROOT)
    message = NAMESPACE_IN_MESSAGE.sub("", message.replace(str(ROOT) + os.sep, ""))
    return "%s::%s" % (rel.as_posix(), message)


def baseline_signature(keys):
    """The signature of one doc's entries in their written order:
    --update-baseline writes it after the block, load_baseline checks it."""
    return hashlib.sha256("\n".join(keys).encode("utf-8")).hexdigest()


def doc_of_key(key):
    return key.split("::", 1)[0]


def write_baseline(path, keys):
    """The entries sorted, grouped by doc, each doc's block followed by
    `# signature <doc>: <digest>`."""
    keys = sorted(keys)
    out = [BASELINE_HEADER]
    block = []
    for key in keys:
        if block and doc_of_key(block[-1]) != doc_of_key(key):
            out.append("%s%s: %s\n" % (SIGNATURE_PREFIX, doc_of_key(block[-1]), baseline_signature(block)))
            block = []
        block.append(key)
        out.append(key + "\n")
    if block:
        out.append("%s%s: %s\n" % (SIGNATURE_PREFIX, doc_of_key(block[-1]), baseline_signature(block)))
    path.write_text("".join(out), encoding="utf-8")
    return len(keys)


def load_baseline(path):
    """(entries as a Counter, the docs whose block was not written by
    --update-baseline). A doc's block is valid when its entries are sorted,
    contiguous, and followed by their signature; a block edited by hand,
    spliced or merged line by line is named, so it can be regenerated with
    --update-baseline <doc>. A missing file is empty and valid."""
    keys = []
    bad = set()
    done = set()          # docs whose signature was read
    block = []
    if path.exists():
        for raw in path.read_text(encoding="utf-8").splitlines():
            line = raw.strip()
            if line.startswith(SIGNATURE_PREFIX):
                doc, _, digest = line[len(SIGNATURE_PREFIX):].partition(": ")
                if (not block or doc_of_key(block[-1]) != doc or doc in done
                        or digest.strip() != baseline_signature(block)):
                    bad.add(doc)
                done.add(doc)
                block = []
            elif line and not line.startswith("#"):
                doc = doc_of_key(line)
                if block and doc_of_key(block[-1]) != doc:
                    bad.add(doc_of_key(block[-1]))      # a block without its signature
                    block = []
                if doc in done or (block and line < block[-1]):
                    bad.add(doc)
                block.append(line)
                keys.append(line)
        if block:
            bad.add(doc_of_key(block[-1]))
    return collections.Counter(keys), sorted(bad)


def baseline_name(path):
    """The baseline's path as a message names it: repository-relative where it
    is in the repository, as given otherwise (a --baseline elsewhere)."""
    try:
        return str(path.resolve().relative_to(ROOT))
    except ValueError:
        return str(path)


def hand_edited(path, docs):
    """The message for blocks not written by --update-baseline: which docs,
    and the command that rewrites exactly those."""
    return ("%s: the entries of %d doc(s) were not written by --update-baseline (their signature "
            "does not match them, or they are out of order or split): rewrite them with\n"
            "    python3 scripts/check_doc_examples.py --update-baseline %s\n"
            "(the other docs' entries are kept), or the whole file with --all --update-baseline."
            % (baseline_name(path), len(docs), " ".join(docs)))


def check_doc(path, args, index, flags, pch):
    try:
        return Doc(path, index, args, flags, pch).check()
    except Exception as exc:     # a checker bug must not hide the other docs
        return {"doc": str(path), "blocks": 0, "findings": [(0, "checker failed: %r" % exc)], "context": {},
                "notes": []}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("docs", nargs="*", type=Path)
    parser.add_argument("--work", type=Path, default=ROOT / "build" / "doc-examples",
                        help="where the shared header and generated sources go")
    parser.add_argument("--clang", default=shutil.which("clang++") or "clang++")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    parser.add_argument("--show-context", action="store_true",
                        help="also list the names a doc's snippets use without declaring")
    parser.add_argument("--all", action="store_true",
                        help="every component doc and marked header, not only the Examples docs (what CI checks)")
    parser.add_argument("--strict", action="store_true",
                        help="fail only on findings not in the baseline (CI gate)")
    parser.add_argument("--baseline", type=Path, default=BASELINE,
                        help="findings that predate the CI check")
    parser.add_argument("--update-baseline", action="store_true",
                        help="rewrite the baseline from the docs checked and exit: with --all the whole "
                             "file, with docs named their entries replaced and the rest kept")
    parser.add_argument("--pch-key", action="store_true",
                        help="print what the shared precompiled header is built from, as a digest, and exit "
                             "(the CI cache key)")
    args = parser.parse_args()
    if args.pch_key:
        print(pch_key(base_flags(), args.clang))
        return 0
    if args.docs:
        docs = args.docs
    elif args.all:
        docs = component_docs() + marked_headers()
    else:
        docs = sorted((ROOT / "Docs" / "UltraCanvas").glob("*Examples*.md"))
    docs = [d.resolve() for d in docs]
    args.work.mkdir(parents=True, exist_ok=True)

    flags = base_flags()
    pch = build_pch(args.work, "umbrella", flags, args.clang)
    index = HeaderIndex()

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda d: check_doc(d, args, index, flags, pch), docs))

    if args.update_baseline:
        keys = [finding_key(r["doc"], msg) for r in results for _, msg in r["findings"]]
        if not args.all:
            # The docs checked replace their own entries; every other doc's
            # entries are kept as they are, so a partial run can update the
            # file without a run over the whole tree.
            checked = {finding_key(r["doc"], "") for r in results}
            previous, bad = load_baseline(args.baseline)
            bad = [d for d in bad if d + "::" not in checked]      # a doc checked is rewritten anyway
            if bad:
                print(hand_edited(args.baseline, bad))
                return 1
            keys += [k for k in previous.elements() if doc_of_key(k) + "::" not in checked]
        count = write_baseline(args.baseline, keys)
        print("check_doc_examples: wrote %d entries to %s" % (count, baseline_name(args.baseline)))
        return 0
    if args.strict:
        baseline, bad = load_baseline(args.baseline)
        if bad:
            print(hand_edited(args.baseline, bad))
            return 1
        return report_against_baseline(results, baseline, bool(args.all))

    total = 0
    for r in results:
        total += len(r["findings"])
        status = "ok" if not r["findings"] else "%d finding(s)" % len(r["findings"])
        print("%s: %d blocks, %s" % (r["doc"], r["blocks"], status))
        for line, msg in r["findings"]:
            print("  %s:%d: %s" % (r["doc"], line, msg) if line else "  %s: %s" % (r["doc"], msg))
        for note in r["notes"]:
            print("  note: " + note)
        if args.show_context and r["context"]:
            print("  context (untyped names): " + ", ".join(
                "%s@%s" % (k, ",".join(map(str, v[:3]))) for k, v in sorted(r["context"].items())))
    print("%d doc(s), %d finding(s)" % (len(results), total))
    return 1 if total else 0


def report_against_baseline(results, baseline, whole_tree):
    """CI: print and fail on the findings beyond the baseline, and on the
    baseline entries no longer found, so the file shrinks the moment a
    proposal's API is written. A partial run cannot tell "fixed" from "not
    looked at", so an entry of a doc not checked (or no longer there) is
    reported only when the whole tree was (--all)."""
    left = collections.Counter(baseline)
    fresh = []
    known = 0
    for r in results:
        for line, msg in r["findings"]:
            key = finding_key(r["doc"], msg)
            if left[key] > 0:
                left[key] -= 1
                known += 1
            else:
                fresh.append((r["doc"], line, msg))
    checked = {finding_key(r["doc"], "") for r in results}
    gone = sorted(k for k, n in left.items()
                  if n > 0 and (whole_tree or k.split("::", 1)[0] + "::" in checked))
    for doc, line, msg in fresh:
        print("%s:%d: %s" % (doc, line, msg) if line else "%s: %s" % (doc, msg))
    if gone:
        print("\n%d baseline entr%s no longer found - the doc has caught up, so remove %s "
              "in this change (python3 scripts/check_doc_examples.py --all --update-baseline, "
              "or --update-baseline <doc>... for the docs changed):"
              % (len(gone), "y is" if len(gone) == 1 else "ies are", "it" if len(gone) == 1 else "them"))
        for key in gone:
            print("  " + key)
    if fresh:
        print("\n%d new finding(s) in %d doc(s). Fix the snippet, or declare what it assumes in a "
              "<!-- doc-check: ... --> comment (see the top of scripts/check_doc_examples.py)."
              % (len(fresh), len(results)))
    if fresh or gone:
        return 1
    print("check_doc_examples: no new findings (%d doc(s); %d baselined finding(s) still to fix - "
          "see %s)." % (len(results), known, BASELINE.name))
    return 0


if __name__ == "__main__":
    sys.exit(main())
