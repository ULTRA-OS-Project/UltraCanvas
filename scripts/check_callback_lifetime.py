#!/usr/bin/env python3
"""Flag a callback that can outlive the object it points at.

An object hands a lambda holding `this` to something that lives on after it -
a dialog, a timer, the queue of the UI thread, a window, a service's list of
listeners - and is destroyed first. The callback then runs on freed memory:

    void MediaPage::AskForFolder() {
        UltraCanvasFileLoader::SelectFolder(options,
            [this](DialogResult, const std::string& folder) {
                ShowFolder(folder);          // the page is gone: a crash
            });
    }

A tab is closed, a page changed or a window closed while the question is still
on the screen, and the answer comes back to nobody. It crashed the Filer, the
colour picker, the image viewer and the media viewer the same way, each found
by hand - and only under the right order of clicks, which is why a test run
does not find the next one.

What is reported - a callback that holds the enclosing object raw (`[this]`,
`[self = this]`, `[self]` after `auto* self = this`, `std::bind(..., this)`),
or, in an answer, a task or a timer, one of its widgets (`[label = label.get()]`,
`[line]` after `auto* line = now.get()`) - a page that is replaced while its
question is still open takes the widgets with it:

  answer
      The answer of a dialog: UltraCanvasFileLoader's and
      UltraCanvasDialogManager's dialogs, UltraCanvasAlert, `onResult = ...`,
      and a function of the same program that only passes its own callback on
      to one of them (`ConfirmDelete(text, [this] { ... })`).

  task
      `PostToUIThread(...)`, which runs at a later turn of the event loop.

  timer
      `StartTimer(...)` in a class whose destructor stops no timer, or whose
      id is thrown away, so nobody can stop it.

      For these three the callback itself asks whether the object is still
      there, and the capture says which token it asks:

          [this, here = weak_from_this()] { if (here.expired()) return; ... }
          [weak = weak_from_this()] { if (auto self = weak.lock()) ... }
          [line, here = line->weak_from_this()] { if (here.expired()) return; ... }
          [this, alive = alive_] { if (!alive->load()) return; ... }

      An object's own helper that only passes its callback on (`Later(task)`)
      is the one place to ask in: it is reported, not each call of it.

  window
      A callback left with a window: `window->onWindowClosed = ...`,
      `window->eventCallback = ...`, `SetEventCallback(...)`,
      `InstallWindowEventFilter(...)`. The destructor closes the window or
      takes the callback off; an element takes it off in SetWindow(), because
      an element leaving its window is told so there and has no window left to
      ask by the time its destructor runs.

  listener
      `AddListener(...)`, `AddChangeHandler(...)`, `Add...Observer(...)` in a
      class whose destructor removes none.

What is not reported, because the object cannot go first: an object main()
itself creates (the loop has ended before it is destroyed, and the loop closes
every window before it ends), a static one, the value members of either, and a
window class's callback on its own window. Nor an `eventCallback` of something
the same function gives to AddChild(): that is an element, not a window, and
its callbacks go with it like its onClick.

The check reads text, not types, one class at a time. It cannot see that a page
is never destroyed while its window lives, or that somebody else closes the
window - such a site says so where it is:

    // callback-lifetime-ok: <why the object is still there>

on the line of the call or in the comment right above it. The sites that were
in the tree when the check was written are in
`scripts/callback_lifetime_baseline.txt`; only more of them fail.

Usage:
    python3 scripts/check_callback_lifetime.py            # report
    python3 scripts/check_callback_lifetime.py --strict   # CI: exit 1 if new
    python3 scripts/check_callback_lifetime.py --self-test
"""
from __future__ import annotations

import argparse
import bisect
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

SEARCH_ROOTS = [
    "UltraCanvas/core",
    "UltraCanvas/include",
    "UltraCanvas/dialogs",
    "UltraCanvas/Plugins",
    "UltraCanvas/OS",
    "UltraCanvas/libspecific",
    "Apps",
    "SmartHome",
    "UltraAI",
    "UltraCloud",
]
SKIP_PARTS = {"third_party", "3rdparty", "build", "cmake-build-debug", "tests", "Tests"}
SOURCE_SUFFIXES = {".cpp", ".h", ".hpp", ".mm"}

# A comment, a raw string, a string, a character. A digit separator (1'000) is
# not the start of a character.
BLANK_RE = re.compile(
    r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"'
    r"|(?<![0-9A-Fa-f])'(?:\\.|[^'\\\n])*'", re.S)
EXEMPT_RE = re.compile(r"//\s*callback-lifetime-ok:\s*\S")

KEYWORDS = {"if", "for", "while", "switch", "catch", "return", "sizeof", "else", "do",
            "decltype", "alignas", "noexcept"}
CLASS_HEAD_RE = re.compile(
    r"\b(?:class|struct)\s+(?:\w+\s+)*?(\w+)\s*(?:final\s*)?(?::(?!:)([^{};]*))?$")
METHOD_HEAD_RE = re.compile(r"(?:\b(\w+)\s*(?:<[^<>]*>)?\s*::\s*)?(~?\w+)\s*\($")
MAIN_RE = re.compile(r"\bint\s+(?:\w+\s+)?(?:main|\w*Main)\s*\([^;{]*\)\s*\{")

# --- what runs later -------------------------------------------------------
LOADER_DIALOGS = (r"OpenFileDialog|OpenMultipleFilesDialog|SaveFileDialog|SelectFolder\w*|"
                  r"Show\w*Dialog|RequestPassword\w*|AskPassword\w*")
LATE_RE = re.compile(
    r"\b(?:(?P<timer>StartTimer)|(?P<task>PostToUIThread)|"
    r"(?P<answer>UltraCanvasFileLoader\s*::\s*(?:" + LOADER_DIALOGS + r")|"
    r"UltraCanvasDialogManager\s*::\s*Show\w+|UltraCanvasAlert\s*::\s*\w+|"
    r"(?<=->)ShowModal|(?<=\.)ShowModal))\s*\(")
ANSWER_ASSIGN_RE = re.compile(
    r"(?:->|\.)\s*(onResult|onFileSelected|onFilesSelected|onInputComplete|onAnswer)"
    r"\s*=\s*(?=\[)")
# --- what a window keeps ---------------------------------------------------
WINDOW_ASSIGN_RE = re.compile(
    r"(?:->|\.)\s*(eventCallback|onWindow[A-Z]\w*|onFrameRendered)\s*=\s*(?=\[)")
WINDOW_CALL_RE = re.compile(
    r"(?P<obj>(?:->|\.)\s*)?\b(?P<name>SetEventCallback|InstallWindowEventFilter|"
    r"InstallEventFilter)\s*\(")
# --- what a service keeps --------------------------------------------------
LISTENER_RE = re.compile(
    r"(?:->|\.|::)\s*(AddChangeHandler|AddListener|Add[A-Z]\w*Listener|AddObserver|"
    r"Add[A-Z]\w*Observer|AddHostAppearanceHandler|RegisterGlobalEventHandler)\s*\(")
KEYWORD_RE = re.compile(
    r"StartTimer|PostToUIThread|Dialog|UltraCanvasAlert|ShowModal|onResult|onAnswer|"
    r"onInputComplete|onFileSelected|onFilesSelected|eventCallback|onWindow[A-Z]|"
    r"onFrameRendered|SetEventCallback|InstallEventFilter|InstallWindowEventFilter|"
    r"Listener\b|ChangeHandler|Observer\b|EventHandler")

# --- what a destructor does about it ---------------------------------------
TAKES_FILTER_OFF_RE = re.compile(r"\bUn[iI]nstall(?:Window)?EventFilter\s*\(")
LETS_WINDOW_GO_RE = re.compile(
    r"\b(?:Perform|Request|Force)?Close(?:Window)?\s*\(|\bDestroy\w*\s*\(|"
    r"(?:eventCallback|onWindow\w+|onFrameRendered)\s*=\s*(?:nullptr|\{\s*\})|"
    r"\bSetEventCallback\s*\(\s*(?:nullptr|\{\s*\})")
REMOVES_LISTENER_RE = re.compile(
    r"\b(?:Remove|Unregister|Unsubscribe|Detach)\w*\s*\(")
STOPS_TIMER_RE = re.compile(r"\bStopTimer\s*\(")
TIMER_KEPT_RE = re.compile(r"(?:=|\breturn|\bpush_back\s*\(|\binsert\s*\(|\bemplace_back\s*\()"
                           r"[\w\s:>.()*&-]*$")

WINDOW_BASES = {"UltraCanvasWindowBase", "UltraCanvasWindow", "UltraCanvasModalDialog"}
ELEMENT_BASES = {"UltraCanvasUIElement", "UltraCanvasContainer"}


def is_child(src: "Source", fn: "Scope", pos: int) -> bool:
    """Whether what the callback at `pos` is given to - `row` in
    `row->SetEventCallback(...)` - is put into a container by this function."""
    m = re.search(r"([A-Za-z_]\w*(?:(?:\.|->)[A-Za-z_]\w*)*)\s*$", src.code[fn.start:pos])
    if not m:
        return False
    names = {m.group(1)}
    body = src.code[fn.start:fn.end]
    alias = re.search(r"\b" + re.escape(m.group(1)) + r"\s*=\s*([\w.>-]+?)\.get\(\)", body)
    if alias:
        names.add(alias.group(1))
    return any(re.search(r"\bAddChild\s*\(\s*" + re.escape(n) + r"\s*[,)]", body) for n in names)


def blank(src: str) -> str:
    """Blank out comments and literals, keeping offsets and lines."""
    return BLANK_RE.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), src)


def match_brackets(code: str) -> dict[int, int]:
    """Where each (, [ and { closes. A stray closing bracket - one branch of an
    #if - is skipped rather than shifting everything after it."""
    pair = {")": "(", "]": "[", "}": "{"}
    closes: dict[int, int] = {}
    stack: list[int] = []
    for m in re.finditer(r"[()\[\]{}]", code):
        ch, i = m.group(0), m.start()
        if ch in "([{":
            stack.append(i)
            continue
        for depth in range(len(stack) - 1, max(-1, len(stack) - 4), -1):
            if code[stack[depth]] == pair[ch]:
                closes[stack[depth]] = i
                del stack[depth:]
                break
    return closes


def split_top(text: str) -> list[str]:
    """Split on the commas outside (), <>, [] and {}."""
    parts, depth, start = [], 0, 0
    for m in re.finditer(r"->|[(<\[{)>\]},]", text):
        tok = m.group(0)
        if tok == "->":
            continue
        if tok in "(<[{":
            depth += 1
        elif tok == ",":
            if depth == 0:
                parts.append(text[start:m.start()])
                start = m.end()
        else:
            depth = max(0, depth - 1)
    parts.append(text[start:])
    return parts


class Scope:
    """A class or the body of an outermost function."""
    __slots__ = ("kind", "name", "cls", "start", "end", "params")

    def __init__(self, kind: str, name: str, cls: str | None, start: int, end: int,
                 params: str):
        self.kind, self.name, self.cls = kind, name, cls
        self.start, self.end, self.params = start, end, params


class Source:
    """One file: its text without comments and literals, and what is in it."""

    def __init__(self, path: Path, raw: str, root: Path):
        self.path = path
        try:
            self.rel = path.relative_to(root).as_posix()
        except ValueError:
            self.rel = path.as_posix()
        self.raw_lines = raw.split("\n")
        self.code = blank(raw)
        self.closes = match_brackets(self.code)
        self.opens = {c: o for o, c in self.closes.items()}
        self.scopes = self._scopes()
        self.functions = [s for s in self.scopes if s.kind == "function"]
        self._starts = [s.start for s in self.functions]
        self._lines = [m.start() for m in re.finditer("\n", self.code)]

    @property
    def area(self) -> str:
        """The program or the framework: where a name means one thing."""
        parts = self.rel.split("/")
        return "/".join(parts[:2]) if parts[0] == "Apps" else parts[0]

    def line_of(self, pos: int) -> int:
        return bisect.bisect_left(self._lines, pos) + 1

    def _head(self, brace: int) -> str:
        """The text between the end of the previous statement and `brace`."""
        code, j = self.code, brace - 1
        while j >= 0:
            ch = code[j]
            if ch in ")]" and j in self.opens:
                j = self.opens[j] - 1
                continue
            if ch == "}":
                # `a{1}, b{2} {`: an initialiser in a constructor's list.
                follows = code[j + 1:brace].lstrip()[:1]
                before = code[max(0, self.opens.get(j, 0) - 40):self.opens.get(j, 0)].rstrip()
                if j in self.opens and follows in ("", ",") and re.search(r"[\w>]$", before) \
                        and not re.search(r"\b(?:else|do|try|const|override|noexcept)$", before):
                    j = self.opens[j] - 1
                    continue
                break
            if ch in ";{([":
                break
            j -= 1
        return code[j + 1:brace].rstrip()

    def _scopes(self) -> list[Scope]:
        out: list[Scope] = []
        open_scopes: list[Scope] = []
        for m in re.finditer(r"\{", self.code):
            i = m.start()
            end = self.closes.get(i, len(self.code))
            while open_scopes and open_scopes[-1].end < i:
                open_scopes.pop()
            inside = open_scopes[-1] if open_scopes else None
            if inside and inside.kind == "function":
                # Only a class inside a function is of interest: its methods
                # are functions of their own.
                near = self.code[max(0, i - 300):i]
                if "struct" not in near and "class" not in near:
                    continue
            head = self._head(i)
            cls = CLASS_HEAD_RE.search(head)
            scope = None
            if cls and "enum" not in head[:cls.start()].split()[-1:]:
                scope = Scope("class", cls.group(1), cls.group(1), i, end, cls.group(2) or "")
            elif (inside is None or inside.kind == "class") and ")" in head:
                scope = self._function(head, i, end, inside.name if inside else None)
            if scope:
                out.append(scope)
                open_scopes.append(scope)
        return out

    def _function(self, head: str, brace: int, end: int, cls: str | None) -> Scope | None:
        # _head() drops trailing blanks, so this is where it really starts.
        offset = self.code.rfind(head, 0, brace)
        k = 0
        while True:
            k = head.find("(", k)
            if k < 0:
                return None
            close = self.closes.get(offset + k)
            if close is None:
                return None
            name = METHOD_HEAD_RE.search(head[:k + 1])
            if name and name.group(2) not in KEYWORDS:
                return Scope("function", name.group(2), name.group(1) or cls, brace, end,
                             self.code[offset + k + 1:close])
            k = close - offset + 1

    def function_at(self, pos: int) -> Scope | None:
        """The innermost function `pos` is in (a class in a function has
        functions of its own)."""
        for k in range(bisect.bisect_left(self._starts, pos) - 1, -1, -1):
            if self.functions[k].end > pos:
                return self.functions[k]
            if self.functions[k].cls is None:
                break   # only a class has functions inside another one
        return None


class Lambda:
    def __init__(self, captures: str, body: str):
        self.captures = [" ".join(c.split()) for c in split_top(captures)]
        self.body = body


def lambda_at(src: Source, pos: int) -> Lambda | None:
    """The lambda whose `[` is at `pos`."""
    close = src.closes.get(pos)
    if src.code[pos:pos + 1] != "[" or close is None:
        return None
    after = re.compile(r"\s*(\()?").match(src.code, close + 1)
    at = after.end()
    if after.group(1):
        end = src.closes.get(after.start(1))
        if end is None:
            return None
        at = end + 1
    head = re.compile(r"[^{};]*\{").match(src.code, at)
    if not head:
        return None
    brace = head.end() - 1
    return Lambda(src.code[pos + 1:close], src.code[brace + 1:src.closes.get(brace, brace)])


def raw_pointer(lam: Lambda, src: Source, fn: Scope) -> tuple[str, str] | None:
    """A capture that is `x.get()` - an object some shared_ptr here still owns,
    held without its share - and the name of that `x`."""
    for cap in lam.captures:
        direct = re.match(r"^\w+ = (\w+)\.get\(\)$", cap)
        if direct:
            return cap, direct.group(1)
        if re.match(r"^\w+$", cap) and cap != "this":
            put = re.search(rf"\*\s*(?:const\s+)?{cap}\s*=\s*(\w+)\s*\.\s*get\s*\(\s*\)\s*;",
                            src.code[fn.start:fn.end])
            if put:
                return f"{cap} (= {put.group(1)}.get())", put.group(1)
    return None


def raw_owner(lam: Lambda, src: Source, fn: Scope) -> str | None:
    """The capture that holds the enclosing object without keeping it alive."""
    before = src.code[fn.start:fn.end]
    for cap in lam.captures:
        if cap == "this":
            return "this"
        if re.match(r"^\w+ = this$", cap):
            return cap
        if re.match(r"^\w+$", cap) and re.search(
                rf"\b(?:auto|\w+)\s*\*?\s*(?:const\s+)?{cap}\s*=\s*this\s*[;,]", before):
            return f"{cap} (= this)"
        if cap in ("=", "&") and fn.cls and re.search(r"\bthis\b", lam.body):
            return f"[{cap}] with this"
    return None


def asks_first(lam: Lambda, src: Source, fn: Scope) -> bool:
    """True when the body asks a captured token whether the object is there, or
    the callback keeps the object itself alive. The object held raw is no
    token: reading `self->closed` is already the crash."""
    for cap in lam.captures:
        alone = Lambda(cap, "")
        if raw_owner(alone, src, fn) or raw_pointer(alone, src, fn):
            continue
        if "shared_from_this()" in cap and "weak" not in cap:
            return True
        name = re.match(r"^&?(\w+)", cap)
        if not name or name.group(1) == "this":
            continue
        n = name.group(1)
        # `weak.expired()`, `weak.lock()`, `alive->load()`, and the value of a
        # shared bool in a condition: `if (!*alive)`, `if (still && *still)`.
        if re.search(rf"\b{n}\s*\.\s*(?:expired|lock)\s*\(|\b{n}\s*->\s*load\s*\(|"
                     rf"(?:\bif\s*\(\s*|!\s*|&&\s*|\|\|\s*)\*\s*{n}\b(?!\s*(?:->|\.|\[))",
                     lam.body):
            return True
        # `if (!alive)`, `if (state->gone)`: a token by its name, not any flag.
        if re.search(r"alive|weak|token|life|guard|still|here", n, re.I):
            if re.search(rf"\bif\s*\([^;{{}}]*\b{n}\b", lam.body):
                return True
        elif re.search(rf"\bif\s*\([^;{{}}]*\b{n}\s*(?:->|\.)\s*\w*"
                       rf"(?:alive|gone|closed|cancelled|stopped)\b", lam.body, re.I):
            return True
    return False


class Finding:
    WHY = {
        "answer": "the answer can come after {cls} is gone",
        "task": "the task can run after {cls} is gone",
        "timer": "the timer can fire after {cls} is gone",
        "window": "the window can outlive {cls}, and {cls} does not take it off",
        "listener": "{cls} is never removed from the list",
    }

    def __init__(self, src: Source, pos: int, kind: str, call: str, capture: str, fn: Scope,
                 helper: bool = False):
        self.rel, self.line = src.rel, src.line_of(pos)
        self.helper = helper
        self.kind, self.call, self.capture = kind, call, capture
        self.cls, self.fn = fn.cls or "-", fn.name

    @property
    def key(self) -> str:
        """Identity that survives edits elsewhere in the file (no line number)."""
        return f"{self.rel}::{self.kind}::{self.cls}::{self.fn}::{self.call}"

    def __str__(self) -> str:
        holds = (f"passes on `{self.capture}`, which holds `this`" if self.helper
                 else f"holds `{self.capture}`")
        gone = self.cls if "get()" not in self.capture else "what it points at"
        where = f"{self.cls}::{self.fn}" if self.cls != "-" else self.fn
        return (f"{self.rel}:{self.line}: {self.kind}: {self.call} in {where} {holds} - "
                + self.WHY[self.kind].format(cls=gone))


class Classes:
    """The classes of the tree: their bases and the text of their methods."""

    def __init__(self, sources: list[Source]):
        self.bases: dict[tuple[str, str], list[str]] = {}
        self.methods: dict[tuple[str, str], dict[str, str]] = defaultdict(dict)
        self.areas: dict[str, set[str]] = defaultdict(set)
        self.declared_static: set[tuple[str, str, str]] = set()
        self.owners: dict[str, set[tuple[str, str]]] = defaultdict(set)
        self._cleaned: dict[tuple, str] = {}
        members: list[tuple[str, str, str]] = []
        made_by_main: set[tuple[str, str]] = set()
        for src in sources:
            for s in src.scopes:
                if s.kind == "class":
                    key = (src.area, s.name)
                    self.areas[s.name].add(src.area)
                    found = [re.sub(r"<.*", "", b, flags=re.S) for b in split_top(s.params)]
                    found = [re.sub(r"\b(?:public|protected|private|virtual)\b", "", b)
                             .strip().split("::")[-1].strip() for b in found]
                    self.bases.setdefault(key, []).extend(b for b in found if b)
                    body = src.code[s.start:s.end]
                    members.append((src.area, s.name, body))
                    for m in re.finditer(r"\bstatic\s[^;{}()]*?\b(\w+)\s*\(", body):
                        self.declared_static.add((src.area, s.name, m.group(1)))
                elif s.cls:
                    self.owners[s.name].add((src.area, s.cls))
                    text = self.methods[(src.area, s.cls)]
                    text[s.name] = text.get(s.name, "") + src.code[s.start:s.end]
            for m in MAIN_RE.finditer(src.code):
                body = src.code[m.end() - 1:src.closes.get(m.end() - 1, len(src.code))]
                for made in re.finditer(
                        r"\bmake_(?:unique|shared)\s*<\s*(?:\w+\s*::\s*)*(\w+)\s*>|"
                        r"[;{}]\s*(?:static\s+)?(?:\w+\s*::\s*)*([A-Z]\w+)\s+\w+\s*(?=[;({])",
                        body):
                    made_by_main.add((src.area, made.group(1) or made.group(2)))
            # `static Service instance;` goes after main() has returned.
            for m in re.finditer(r"\bstatic\s+(?:\w+\s*::\s*)*([A-Z]\w+)\s+\w+\s*[;{]",
                                 src.code):
                made_by_main.add((src.area, m.group(1)))
        # A value member lives exactly as long as the object it is in.
        self.lives_with_program = set(made_by_main)
        grew = True
        while grew:
            grew = False
            for area, name, body in members:
                if (area, name) not in self.lives_with_program:
                    continue
                for m in re.finditer(r"[;{}:]\s*(?:\w+\s*::\s*)*([A-Z]\w+)\s+\w+\s*(?=[;{])",
                                     body):
                    key = (area, m.group(1))
                    if key in self.bases and key not in self.lives_with_program:
                        self.lives_with_program.add(key)
                        grew = True

    def _home(self, area: str, name: str) -> tuple[str, str]:
        if (area, name) in self.bases or (area, name) in self.methods:
            return area, name
        others = self.areas.get(name, set())
        return ("UltraCanvas" if "UltraCanvas" in others or len(others) != 1
                else next(iter(others)), name)

    def line_of_descent(self, area: str, name: str) -> list[tuple[str, str]]:
        """The class and every class it is derived from."""
        out, todo = [], [self._home(area, name)]
        while todo:
            key = todo.pop()
            if key in out:
                continue
            out.append(key)
            todo.extend(self._home(key[0], b) for b in self.bases.get(key, []))
        return out

    def reached_from(self, key: tuple[str, str], method: str, depth: int = 3) -> str:
        """The text of `method` and of the class's own methods it calls."""
        methods = self.methods.get(key, {})
        seen: set[str] = set()
        level = [method]
        text = []
        for _ in range(depth + 1):
            following = []
            for name in level:
                if name in seen or name not in methods:
                    continue
                seen.add(name)
                text.append(methods[name])
                following.extend(w for w in re.findall(r"\b(\w+)\s*\(", methods[name])
                                 if w in methods)
            level = following
        return "\n".join(text)

    def is_a(self, area: str, name: str, bases: set[str]) -> bool:
        return any(k[1] in bases for k in self.line_of_descent(area, name))

    def clean_up(self, area: str, name: str, *methods: str) -> str:
        """What the class and its own bases do when they go. The framework's
        base of every element or window is left out: what it does for itself
        says nothing about a callback the derived class left elsewhere."""
        asked = (area, name, methods)
        if asked in self._cleaned:
            return self._cleaned[asked]
        text = []
        for key in self.line_of_descent(area, name):
            if key[1] in WINDOW_BASES | ELEMENT_BASES and key[1] != name:
                continue
            for method in methods or ("~" + key[1],):
                text.append(self.reached_from(key, method))
        self._cleaned[asked] = "\n".join(text)
        return self._cleaned[asked]


def argument_lambdas(src: Source, fn: Scope, open_paren: int):
    """(position, lambda, name) for each argument: a lambda written there, a
    local it was put into first, or the bare name of something passed on."""
    close = src.closes.get(open_paren)
    if close is None:
        return
    pos = open_paren + 1
    for arg in split_top(src.code[open_paren + 1:close]):
        at = pos + len(arg) - len(arg.lstrip())
        pos += len(arg) + 1
        text = arg.strip()
        if text.startswith("["):
            lam = lambda_at(src, at)
            if lam:
                yield at, lam, None
            continue
        bound = re.match(r"^(?:std\s*::\s*)?bind\s*\((.*)\)$", text, re.S)
        if bound and any(a.strip() == "this" for a in split_top(bound.group(1))):
            yield at, Lambda("this", ""), None
            continue
        name = re.match(r"^(?:std\s*::\s*move\s*\(\s*(\w+)\s*\)|(\w+))$", text)
        if name:
            n = name.group(1) or name.group(2)
            put = list(re.finditer(rf"\b{n}\s*=\s*(?=\[)", src.code[fn.start:open_paren]))
            lam = lambda_at(src, fn.start + put[-1].end()) if put else None
            yield at, lam, n


def handed_in(fn: Scope, aliases: set[str]) -> set[str]:
    """The callbacks a function takes: its std::function parameters, written
    out or by the name a `using` gives the type."""
    names = set()
    for param in split_top(fn.params):
        m = re.search(r"(?:\bfunction\s*<.*>|\b(\w+))\s*(?:const\s*)?&{0,2}\s*\b(\w+)\s*(?:=.*)?$",
                      " ".join(param.split()))
        if m and (m.group(1) is None or m.group(1) in aliases):
            names.add(m.group(2))
    return names


class Helper:
    """A function that only passes its callback on to something that runs later,
    without asking anything first."""

    def __init__(self, src: Source, pos: int, kind: str, call: str, name: str, fn: Scope):
        self.src, self.pos, self.kind, self.call, self.name, self.fn = \
            src, pos, kind, call, name, fn


class Checker:
    def __init__(self, sources: list[Source]):
        self.sources = sources
        self.classes = Classes(sources)
        self.findings: list[Finding] = []
        # `using RichDialogClosed = std::function<void(bool)>;`
        self.aliases = {m.group(1) for src in sources
                        for m in re.finditer(r"\busing\s+(\w+)\s*=\s*(?:std\s*::\s*)?function\s*<",
                                             src.code)}
        # By (area, class or None, function).
        self.helpers: dict[tuple[str, str | None, str], Helper] = {}

    def run(self) -> list[Finding]:
        for src in self.sources:
            if KEYWORD_RE.search(src.code):
                self._late(src)
                self._window(src)
                self._listener(src)
        # Who calls a helper - another helper, perhaps, so until no new one
        # turns up.
        done: set[tuple[str, str | None, str]] = set()
        while set(self.helpers) - done:
            fresh = set(self.helpers) - done
            done |= fresh
            self._callers({key[2] for key in fresh}, fresh)
        unique = {(f.rel, f.line, f.kind, f.call): f for f in self.findings}
        return sorted(unique.values(), key=lambda f: (f.rel, f.line))

    # -- deciding ----------------------------------------------------------
    def _report(self, src: Source, pos: int, kind: str, call: str, lam: Lambda,
                fn: Scope) -> None:
        capture = self._held(src, pos, kind, call, lam, fn)
        if capture and not self._exempt(src, src.line_of(pos)):
            self.findings.append(Finding(src, pos, kind, call, capture, fn))

    def _held(self, src: Source, pos: int, kind: str, call: str, lam: Lambda, fn: Scope,
              depth: int = 0) -> str | None:
        """What the callback holds raw, itself or in a local lambda it takes
        along (`auto write = [line] {...}` and then `[write]`)."""
        forever = fn.cls is not None and self._ends_with_program(src, fn)
        if fn.cls and not forever:
            owner = raw_owner(lam, src, fn)
            if owner:
                return owner
        later = kind in ("answer", "task", "timer")
        # ShowDialog() takes a dialog built here, and the fields its answer
        # reads are the dialog's own.
        if later and call != "ShowDialog" and fn.name != "main":
            pointer = raw_pointer(lam, src, fn)
            if pointer and not (forever and not re.search(
                    rf"(?:\bauto\s+|>\s*){pointer[1]}\s*[=({{;]", src.code[fn.start:fn.end])):
                return pointer[0]
        if later and depth < 2:
            for cap in lam.captures:
                name = re.match(r"^(?:\w+ = )?(?:std::move\()?(\w+)\)?$", cap)
                if not name or name.group(1) == "this":
                    continue
                put = list(re.finditer(rf"\bauto\s+{name.group(1)}\s*=\s*(?=\[)",
                                       src.code[fn.start:pos]))
                inner = lambda_at(src, fn.start + put[-1].end()) if put else None
                if inner and not asks_first(inner, src, fn):
                    held = self._held(src, pos, kind, call, inner, fn, depth + 1)
                    if held:
                        return f"{name.group(1)} > {held}"
        return None

    def _ends_with_program(self, src: Source, fn: Scope) -> bool:
        return self.classes._home(src.area, fn.cls) in self.classes.lives_with_program

    @staticmethod
    def _exempt(src: Source, line: int) -> bool:
        """The marker on the line itself or in the comment right above it."""
        lines = src.raw_lines
        if EXEMPT_RE.search(lines[line - 1]):
            return True
        k = line - 2
        while k >= 0 and lines[k].lstrip().startswith("//"):
            if EXEMPT_RE.search(lines[k]):
                return True
            k -= 1
        return False

    def _handle_late(self, src: Source, pos: int, kind: str, call: str, lam: Lambda | None,
                     name: str | None, fn: Scope) -> None:
        takes = handed_in(fn, self.aliases)
        passed = name if lam is None and name in takes else None
        if lam is not None:
            if asks_first(lam, src, fn):
                return
            for cap in lam.captures:
                held = re.match(r"^(\w+)(?: = (?:std::move\()?(\w+)\)?)?$", cap)
                if held and (held.group(2) or held.group(1)) in takes:
                    passed = held.group(2) or held.group(1)
            self._report(src, pos, kind, call, lam, fn)
        if passed:
            self.helpers.setdefault((src.area, fn.cls, fn.name),
                                    Helper(src, pos, kind, call, passed, fn))

    def _callers(self, names: set[str], fresh: set[tuple[str, str | None, str]]) -> None:
        before = re.compile(r"(?:(\bthis\s*->|->|\.)|\b(\w+)\s*::)\s*$")
        for src in self.sources:
            here = [n for n in names if n in src.code]
            if not here:
                continue
            pattern = re.compile(r"\b(" + "|".join(sorted(map(re.escape, here))) + r")\s*\(")
            for m in pattern.finditer(src.code):
                fn = src.function_at(m.start())
                if not fn:
                    continue
                how = before.search(src.code, max(0, m.start() - 60), m.start())
                through, scope = how.groups() if how else (None, None)
                key, own = self._which(src, fn, through, scope, m.group(1))
                if key not in fresh:
                    continue
                helper = self.helpers[key]
                for _, lam, name in argument_lambdas(src, fn, m.end() - 1):
                    if own and lam is not None:
                        # One place to ask in: the object's own helper.
                        if not asks_first(lam, src, fn) and raw_owner(lam, src, fn):
                            self._report_helper(helper)
                        continue
                    self._handle_late(src, m.start(), helper.kind, m.group(1), lam, name, fn)

    def _which(self, src: Source, fn: Scope, through: str | None, scope: str | None,
               name: str) -> tuple[tuple[str, str | None, str] | None, bool]:
        """The helper a call means, and whether it is the object's own method
        that could ask whether the object is still there."""
        classes = self.classes
        if through and not through.startswith("this"):
            # Of an object whose class this check cannot tell: only when every
            # class with such a method passes its callback on.
            owners = {o for o in classes.owners.get(name, ()) if o[0] in (src.area, "UltraCanvas")}
            keys = [(o[0], o[1], name) for o in owners]
            if keys and all(k in self.helpers for k in keys):
                return keys[0], False
            return None, False
        if scope:
            home = classes._home(src.area, scope)
            if name in classes.methods.get(home, {}):
                return (home[0], home[1], name), False
            return self._free(src, name), False
        if fn.cls:
            for home in classes.line_of_descent(src.area, fn.cls):
                if name in classes.methods.get(home, {}):
                    return ((home[0], home[1], name),
                            (home[0], home[1], name) not in classes.declared_static)
        return self._free(src, name), False

    def _free(self, src: Source, name: str) -> tuple[str, str | None, str] | None:
        for area in (src.area, "UltraCanvas"):
            if (area, None, name) in self.helpers:
                return area, None, name
        return None

    def _report_helper(self, helper: Helper) -> None:
        src, fn = helper.src, helper.fn
        if self._ends_with_program(src, fn) or self._exempt(src, src.line_of(helper.pos)):
            return
        self.findings.append(Finding(src, helper.pos, helper.kind, helper.call, helper.name, fn,
                                     helper=True))

    # -- finding -----------------------------------------------------------
    def _late(self, src: Source) -> None:
        for m in LATE_RE.finditer(src.code):
            fn = src.function_at(m.start())
            if not fn:
                continue
            kind = m.lastgroup
            call = re.sub(r"\s+", "", m.group(kind)).split("::")[-1]
            if kind == "timer" and fn.cls and self._timer_stopped(src, m.start(), fn):
                continue
            for _, lam, name in argument_lambdas(src, fn, m.end() - 1):
                self._handle_late(src, m.start(), kind, call, lam, name, fn)
        for m in ANSWER_ASSIGN_RE.finditer(src.code):
            fn, lam = src.function_at(m.start()), lambda_at(src, m.end())
            if fn and lam:
                self._handle_late(src, m.start(), "answer", m.group(1), lam, None, fn)

    def _timer_stopped(self, src: Source, pos: int, fn: Scope) -> bool:
        statement = re.split(r"[;{}]", src.code[max(0, pos - 200):pos])[-1]
        if not TIMER_KEPT_RE.search(statement):
            return False
        return bool(STOPS_TIMER_RE.search(self.classes.clean_up(src.area, fn.cls)))

    def _window(self, src: Source) -> None:
        for m in WINDOW_ASSIGN_RE.finditer(src.code):
            fn, lam = src.function_at(m.start()), lambda_at(src, m.end())
            if fn and lam:
                own = re.search(r"\bthis\s*$", src.code[:m.start()][-12:])
                self._kept_by_window(src, m.start(), m.group(1), lam, fn, bool(own))
        for m in WINDOW_CALL_RE.finditer(src.code):
            fn = src.function_at(m.start())
            if not fn:
                continue
            own = not m.group("obj") or re.search(r"\bthis\s*$", src.code[:m.start()][-12:])
            for _, lam, _ in argument_lambdas(src, fn, m.end() - 1):
                if lam:
                    self._kept_by_window(src, m.start(), m.group("name"), lam, fn, bool(own))

    def _kept_by_window(self, src: Source, pos: int, call: str, lam: Lambda, fn: Scope,
                        own: bool) -> None:
        if not fn.cls or asks_first(lam, src, fn):
            return
        area, cls = src.area, fn.cls
        if own and self.classes.is_a(area, cls, WINDOW_BASES):
            return
        if call in ("eventCallback", "SetEventCallback") and is_child(src, fn, pos):
            return
        off = TAKES_FILTER_OFF_RE if call.startswith("Install") else LETS_WINDOW_GO_RE
        if call.startswith("Install") and self.classes.is_a(area, cls, ELEMENT_BASES) \
                and not self.classes.is_a(area, cls, WINDOW_BASES):
            tidy = self.classes.clean_up(area, cls, "SetWindow")
        else:
            tidy = self.classes.clean_up(area, cls)
        if off.search(tidy):
            return
        self._report(src, pos, "window", call, lam, fn)

    def _listener(self, src: Source) -> None:
        for m in LISTENER_RE.finditer(src.code):
            fn = src.function_at(m.start())
            if not fn or not fn.cls:
                continue
            if REMOVES_LISTENER_RE.search(self.classes.clean_up(src.area, fn.cls)):
                continue
            for _, lam, _ in argument_lambdas(src, fn, m.end() - 1):
                if lam and not asks_first(lam, src, fn):
                    self._report(src, m.start(), "listener", m.group(1), lam, fn)


def iter_sources(root: Path, roots: list[str]):
    for rel in roots:
        base = root / rel
        for path in sorted(base.rglob("*")):
            if path.suffix in SOURCE_SUFFIXES and not (
                    SKIP_PARTS & set(path.relative_to(root).parts)):
                yield path


def load(root: Path, roots: list[str]) -> list[Source]:
    sources = []
    for path in iter_sources(root, roots):
        sources.append(Source(path, path.read_text(encoding="utf-8", errors="replace"), root))
    return sources


def check(sources: list[Source], roots: list[Path] | None = None) -> list[Finding]:
    findings = Checker(sources).run()
    if roots is None:
        return findings
    wanted = {s.rel for s in sources
              if any(r == s.path or r in s.path.parents for r in roots)}
    return [f for f in findings if f.rel in wanted]


# --- the baseline ----------------------------------------------------------
BASELINE_HEADER = """\
# Callbacks that hold an object they could outlive and are still to be changed,
# recorded so CI can block *new* ones. Each line is
# <path>::<kind>::<class>::<function>::<call>, with ` xN` where the function
# makes that call N times.
#
# Let the callback ask whether the object is still there, or the destructor
# take it off, and remove the line here. One whose object really cannot go
# first says why beside it instead:
#     // callback-lifetime-ok: <why the object is still there>
#
# Do not add to this file to silence a new finding. Regenerate with:
#     python3 scripts/check_callback_lifetime.py --update-baseline
"""


def load_baseline(path: Path) -> Counter:
    known: Counter = Counter()
    if path.exists():
        for raw in path.read_text(encoding="utf-8").splitlines():
            line = raw.split("#", 1)[0].strip()
            if line:
                m = re.match(r"^(.*?)(?: x(\d+))?$", line)
                known[m.group(1)] += int(m.group(2) or 1)
    return known


def baseline_text(findings: list[Finding]) -> str:
    count = Counter(f.key for f in findings)
    return BASELINE_HEADER + "".join(
        f"{key}{f' x{n}' if n > 1 else ''}\n" for key, n in sorted(count.items()))


# --- the self-test ---------------------------------------------------------
# Every line that ends in `// expect` is reported, and no other.
SELF_TEST = {
    "Apps/Sample/Page.h": """
using Closed = std::function<void(bool)>;
class Page : public UltraCanvasContainer {
public:
    ~Page() override { StopAll(); }
    void SetWindow(UltraCanvasWindowBase* win) override;
    void StopAll() { if (app) app->StopTimer(blink); }
    static void Ask(const std::string& text, std::function<void()> then);
    void Later(std::function<void()> task);
    std::shared_ptr<std::atomic<bool>> alive;
    TimerId blink = 0;
};
class Careless : public UltraCanvasContainer {
public:
    ~Careless() override { if (auto* win = GetWindow()) win->UnInstallWindowEventFilter("k"); }
    void Watch();
};
class Viewer {
public:
    ~Viewer() { Hide(); }
    void Hide() { if (window) window->Close(); }
    void Show();
    std::shared_ptr<UltraCanvasWindow> window;
};
class Leaky {
public:
    void Show();
    std::shared_ptr<UltraCanvasWindow> window;
};
class Feed {
public:
    ~Feed() { Board::Instance().RemoveListener(id); }
    void Start() { id = Board::Instance().AddListener([this] { Refresh(); }); }
    void Refresh();
};
class DeafFeed {
public:
    void Start() { id = Board::Instance().AddListener([this] { Refresh(); }); }  // expect
    void Refresh();
};
class OwnWindow : public UltraCanvasWindow {
public:
    void Build() { onWindowClosed = [this] { Forget(); }; this->eventCallback = [this](const UCEvent&) { return false; }; }
    void Forget();
};
class Sidebar {
public:
    void Load() { UltraCanvasFileLoader::OpenFileDialog(o, [this](DialogResult, const std::string&) { Read(); }); }
    void Read();
};
class MainWindow {
public:
    void Open() { UltraCanvasFileLoader::OpenFileDialog(o, [this](DialogResult, const std::string&) { Read(); }); }
    void Read();
    Sidebar side;
};
""",
    "Apps/Sample/Page.cpp": """
void Page::AskForFolder() {
    UltraCanvasFileLoader::SelectFolderDialog(o, [this](DialogResult, const std::string& f) { Go(f); });  // expect
    UltraCanvasFileLoader::SelectFolderDialog(o,
        [this, here = weak_from_this()](DialogResult, const std::string& f) {
            if (here.expired()) return;
            Go(f);
        });
    UltraCanvasFileLoader::SelectFolderDialog(o, [weak = weak_from_this()](DialogResult, const std::string& f) {
        if (auto self = weak.lock()) static_cast<Page*>(self.get())->Go(f);
    });
    // The page is the whole program. callback-lifetime-ok: in the middle of a line counts for nothing
    UltraCanvasFileLoader::SelectFolderDialog(o, [this](DialogResult, const std::string& f) { Go(f); });  // expect
    // callback-lifetime-ok: the dialog is a child of this page and closes with it
    UltraCanvasFileLoader::SelectFolderDialog(o, [this](DialogResult, const std::string& f) { Go(f); });
}
void Page::AskOtherWays() {
    auto* self = this;
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", [self](bool yes) { if (yes) self->Go(""); });  // expect
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", std::bind(&Page::Answer, this, _1));  // expect
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", [self](bool yes) { if (self->onCancelled) self->onCancelled(); });  // expect
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", [this, state](bool yes) { if (state->closed) return; Go(""); });
    auto answer = [this](bool yes) { if (yes) Go(""); };
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", answer);  // expect
    dialog->onResult = [this](DialogResult) { Go(""); };  // expect
    dialog->onResult = [this, alive = alive](DialogResult) { if (!alive->load()) return; Go(""); };
    // A number captured beside `this` asks nothing.
    UltraCanvasDialogManager::ShowConfirmation("Sure?", "T", [this, count](bool yes) { if (count) Go(""); });  // expect
    // ShowConfirmation("In a comment", "T", [this](bool) {});
    Log("UltraCanvasDialogManager::ShowConfirmation(a, b, [this](bool) {})");
}
void Page::Ask(const std::string& text, std::function<void()> then) {
    UltraCanvasDialogManager::ShowConfirmation(text, "T", [then](bool yes) { if (yes) then(); });
}
void AskClosed(const std::string& text, Closed closed) {
    UltraCanvasDialogManager::ShowConfirmation(text, "T", std::move(closed));
}
void Page::Delete() {
    Ask("Delete?", [this] { Go(""); });  // expect
    AskClosed("Delete?", [this](bool) { Go(""); });  // expect
    Ask("Delete?", [this, here = weak_from_this()] { if (!here.expired()) Go(""); });
    std::for_each(all.begin(), all.end(), [this](int i) { Go(""); });
}
void Page::Later(std::function<void()> task) {
    app->PostToUIThread(std::move(task));  // expect
}
void Page::Turn() {
    Later([this] { Go("a"); });
    Later([this] { Go("b"); });
}
void Page::Timers() {
    blink = app->StartTimer(500, true, [this](TimerId) { Go(""); });
    app->StartTimer(80, false, [this](TimerId) { Go(""); });  // expect
    app->StartTimer(80, false, [this, alive = alive](TimerId) { if (*alive) return; if (!*alive) return; Go(""); });
    app->PostToUIThread([this] { Go(""); });  // expect
}
std::shared_ptr<UltraCanvasContainer> MakePage() {
    auto now = CreateLabel("now");
    UltraCanvasLabel* line = now.get();
    button->onClick = [line] {
        UltraCanvasDialogManager::ShowInputDialog("Name", "T", [line](DialogResult, const std::string& t) { line->SetText(t); });  // expect
        UltraCanvasDialogManager::ShowInputDialog("Name", "T", [line, here = line->weak_from_this()](DialogResult, const std::string& t) {
            if (here.expired()) return;
            line->SetText(t);
        });
    };
    auto write = [line](const std::string& t) { line->SetText(t); };
    UltraCanvasDialogManager::ShowInputDialog("Name", "T", [write](DialogResult, const std::string& t) { write(t); });  // expect
    auto writeHere = [line, here = line->weak_from_this()](const std::string& t) { if (!here.expired()) line->SetText(t); };
    UltraCanvasDialogManager::ShowInputDialog("Name", "T", [writeHere](DialogResult, const std::string& t) { writeHere(t); });
    auto form = UltraCanvasDialogManager::CreateDialog(config);
    UltraCanvasDialogManager::ShowDialog(form, [form = form.get()](DialogResult) { form->Read(); });
    return page;
}
void Page::SetWindow(UltraCanvasWindowBase* win) {
    if (auto* old = GetWindow()) old->UnInstallWindowEventFilter("k");
    UltraCanvasContainer::SetWindow(win);
    if (win) win->InstallWindowEventFilter("k", [this](const UCEvent&) { return false; }, types);
}
void Careless::Watch() {
    GetWindow()->InstallWindowEventFilter("k", [this](const UCEvent&) { return false; }, types);  // expect
}
void Viewer::Show() {
    window->onWindowClosed = [this] { Hide(); };
    window->eventCallback = [this](const UCEvent& e) { return Key(e); };
}
void Leaky::AddRows() {
    auto row = CreateContainer("row");
    row->SetEventCallback([this](const UCEvent& e) { return Key(e); });
    list->AddChild(row);
    UltraCanvasContainer* card = c.card.get();
    card->eventCallback = [this](const UCEvent& e) { return Key(e); };
    list->AddChild(c.card);
    list->AddChild(other);
    extra->eventCallback = [this](const UCEvent& e) { return Key(e); };  // expect
}
void Leaky::Show() {
    window->onWindowClosed = [this] { window.reset(); };  // expect
    window->SetEventCallback([this](const UCEvent& e) { return Key(e); });  // expect
    window->onWindowResize = [](int, int) {};
}
""",
    "Apps/Sample/main.cpp": """
int main(int argc, char** argv) {
    UltraCanvasApplication app;
    MainWindow window;
    app.Run();
    return 0;
}
""",
    # The same helper name in another program means another function.
    "Apps/Other/Other.cpp": """
class Board { void Turn() { Later([this] { Go(); }); AskClosed("x", [this](bool) { Go(); }); } };
void Later(std::function<void()> task) { task(); }
""",
}


def self_test() -> int:
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for rel, text in SELF_TEST.items():
            (root / rel).parent.mkdir(parents=True, exist_ok=True)
            (root / rel).write_text(text, encoding="utf-8")
        findings = check(load(root, ["Apps"]))
    got = {(f.rel, f.line) for f in findings}
    want = {(rel, n) for rel, text in SELF_TEST.items()
            for n, line in enumerate(text.split("\n"), start=1)
            if line.rstrip().endswith("// expect")}
    for what, sites in (("missed", want - got), ("reported for nothing", got - want)):
        for rel, n in sorted(sites):
            print(f"  {what}: {rel}:{n}: {SELF_TEST[rel].split(chr(10))[n - 1].strip()}")
    if got != want:
        print("check_callback_lifetime --self-test: FAILED")
        return 1

    # The baseline lets through what it counts, and not one more.
    known = Counter(f.key for f in findings)
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "baseline.txt"
        path.write_text(baseline_text(findings), encoding="utf-8")
        if load_baseline(path) != known:
            print("check_callback_lifetime --self-test: FAILED - the baseline does not "
                  "read back as it was written")
            return 1
    print(f"check_callback_lifetime --self-test: ok ({len(want)} findings where expected, "
          "none elsewhere)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--strict", action="store_true",
                        help="exit non-zero on findings not in the baseline (CI gate)")
    parser.add_argument("--baseline", type=Path,
                        default=REPO_ROOT / "scripts" / "callback_lifetime_baseline.txt",
                        help="file of the sites known when the check was written")
    parser.add_argument("--no-baseline", action="store_true",
                        help="report everything, including the known sites")
    parser.add_argument("--update-baseline", action="store_true",
                        help="rewrite the baseline from the current tree and exit")
    parser.add_argument("--self-test", action="store_true",
                        help="check the rules against built-in examples and exit")
    parser.add_argument("paths", nargs="*",
                        help="report only these files or directories (the whole tree is "
                             "read either way: a destructor is often in another file)")
    args = parser.parse_args()
    if args.self_test:
        return self_test()

    sources = load(REPO_ROOT, SEARCH_ROOTS)
    findings = check(sources, [Path(p).resolve() for p in args.paths] or None)

    if args.update_baseline:
        if args.paths:
            parser.error("--update-baseline takes the whole tree, no paths")
        args.baseline.write_text(baseline_text(findings), encoding="utf-8")
        print(f"check_callback_lifetime: wrote {len(findings)} sites to {args.baseline.name}.")
        return 0

    known = Counter() if args.no_baseline else load_baseline(args.baseline)
    found = Counter(f.key for f in findings)
    # One more than the baseline knows in a function: which of them is the new
    # one cannot be told from here, so all of them are shown.
    fresh = [f for f in findings if found[f.key] > known[f.key]]
    new = sum(max(0, n - known[key]) for key, n in found.items())

    for finding in fresh:
        print(finding)
        if known[finding.key]:
            print(f"    ({known[finding.key]} known in this function, "
                  f"{found[finding.key]} found)")
    gone = [] if args.paths else sorted(k for k, n in known.items() if found[k] < n)
    if gone:
        print(f"{len(gone)} baseline line(s) no longer found - drop them with "
              "--update-baseline:")
        for key in gone:
            print(f"    {key}")
    if fresh:
        print(f"\n{new} new callback(s) that can outlive what they point at, in "
              f"{len(sources)} files.\n"
              "Let the callback ask whether the object is still there "
              "(`here = weak_from_this()`, `if (here.expired()) return;`), or have the "
              "destructor take it off: close the window, UnInstallWindowEventFilter, "
              "StopTimer, RemoveListener. AGENTS.md, and this script's docstring, say "
              "which fits. If the object really cannot go first, say why at the site:\n"
              "    // callback-lifetime-ok: <why the object is still there>")
        return 1 if args.strict else 0

    total = len(findings)
    print(f"check_callback_lifetime: no new findings ({len(sources)} files"
          + (f"; {total} known - see {args.baseline.name}" if total else "") + ").")
    return 0


if __name__ == "__main__":
    sys.exit(main())
