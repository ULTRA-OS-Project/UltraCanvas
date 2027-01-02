"""What a page of the desk is made of, and who may open it and decide on it.

A KIND is one sort of thing the team decides about - a publisher, a payout,
a check - with the AREA its page belongs to (accounts/roles.py). It answers
a list and, for one of them, a SHEET: a title, what it is now, and blocks of
facts, texts, tables and pictures. An ACT is something that may be done
there: what it is called, what it asks for, the permission it needs and the
function that does it - the one the operator's page in the browser calls as
well, so a rule is written once.

The application draws a sheet and knows nothing of what is in it
(Apps/UltraAdminSupport/ui/SupportDesk.cpp). So it offers exactly what the
portal says somebody may do, and `perform` asks for the same again: an act
that is not offered to this operator, for this subject, as it is now, is
refused.

Words of the portal's own are LABELS. The application has them in its
languages (Apps/UltraAdminSupport/ui/DeskTexts.cpp; tests/test_desk.py
compares the two), and shows everything else - names, reasons, what people
wrote - as it is.
"""

from __future__ import annotations

import datetime as dt
from collections.abc import Callable, Iterable
from dataclasses import dataclass, field
from decimal import Decimal, InvalidOperation
from typing import Any

from django.utils import timezone

MOST = 100          # rows of a list at once
TEXT = 4000         # what is written in a field of several lines, unless it says otherwise


class Refused(Exception):
    """What the desk does not do: a code for a program, words for a person."""

    def __init__(self, words: str, code: str = "invalid", status: int = 400) -> None:
        super().__init__(words)
        self.code, self.status = code, status


class Label(str):
    """Words of the portal's own, that the application has in its languages."""

    __slots__ = ()


def iso(moment: dt.datetime | None) -> str:
    return moment.astimezone(dt.timezone.utc).isoformat().replace("+00:00", "Z") if moment else ""


# ---------------------------------------------------------- what is shown

def cell(value: Any) -> dict:
    """One thing of a row, with what it is, so that the application writes
    it as its reader does: words as they are, a label in their language, a
    moment and a day in their form."""
    if isinstance(value, dict):
        return value
    if isinstance(value, Label):
        return {"label": str(value)}
    if isinstance(value, bool):
        return {"label": str(Label("Yes" if value else "No"))}
    if isinstance(value, dt.datetime):
        return {"at": iso(value)}
    if isinstance(value, dt.date):
        return {"at": value.isoformat()}
    if callable(value):
        raise TypeError(f"{value!r} is no value: it was not called")
    return {"text": "" if value is None else str(value)}


def money(amount: Decimal | str | None, currency: str) -> dict:
    return {"amount": f"{Decimal(amount or 0):.2f}", "currency": currency}


def percent(value: Decimal | None) -> dict:
    return {"text": "" if value is None else f"{format(value.normalize(), 'f')} %"}


def link(address: str) -> dict:
    """An address that opens in the browser; only the web's own kind."""
    return {"link": address} if address.startswith(("https://", "http://")) else {"text": address}


def several(*values: Any) -> dict:
    """Sentences one after the other, each in the reader's language."""
    return {"parts": [cell(value) for value in values]}


def opens(kind: str, pk: Any, text: str) -> dict:
    """Something that has a page of its own here."""
    return {"text": text, "open": {"kind": kind, "id": str(pk)}}


def facts(title: Label | str, *rows: tuple[Label, Any]) -> dict:
    """A label and what there is, for each; what is empty is left out."""
    shown = [{"name": str(name), **cell(value)} for name, value in rows if value is not None and value != ""]
    return {"type": "facts", "title": cell(title), "rows": shown}


def words(title: Label | str, text: str) -> dict:
    """What somebody wrote; its title may be their words as well."""
    return {"type": "text", "title": cell(title), "text": text}


def notes(title: Label, lines: Iterable[Any], tone: str = "") -> dict:
    """Lines to read before deciding: what is missing, what speaks against it."""
    return {"type": "notes", "title": cell(title), "lines": [cell(line) for line in lines], "tone": tone}


def table(title: Label, columns: Iterable[Label], rows: Iterable[Iterable[Any]], empty: Label | str = "", more: int = 0) -> dict:
    return {"type": "table", "title": cell(title), "columns": [str(name) for name in columns], "rows": [[cell(value) for value in row] for row in rows],
            "empty": str(empty), "more": more}


def pictures(title: Label, found: Iterable[tuple[str, str]]) -> dict:
    """Pictures the web server serves: (address, what it shows)."""
    return {"type": "pictures", "title": cell(title), "pictures": [{"url": url, **cell(text)} for url, text in found]}


def files(title: Label, found: Iterable[dict]) -> dict:
    """Files the portal hands to this operator alone: `path` is a call of
    the desk, `name` what it is saved as, `logged` whether opening it is
    written to the audit log."""
    return {"type": "files", "title": cell(title), "files": list(found)}


def history(entries) -> dict:
    return {"type": "history", "title": cell(Label("What was done")),
            "rows": [{"at": iso(entry.created), "by": entry.actor_name, "action": entry.action, "detail": entry.detail} for entry in entries]}


def badge(name: Label, tone: str = "") -> dict:
    """What it is now. The tones: good, bad, wait, info, or none."""
    return {"label": str(name), "tone": tone}


@dataclass
class Sheet:
    title: Any                                   # words, a label, or several()
    about: str = ""                              # a line under the title
    badges: list[dict] = field(default_factory=list)
    blocks: list[dict] = field(default_factory=list)
    version: str = ""                            # what was looked at: a decision names it
    page: str = ""                               # where people see it, in the browser


@dataclass
class Row:
    id: str
    title: Any
    line: list[Any] = field(default_factory=list)
    badges: list[dict] = field(default_factory=list)


@dataclass
class Listing:
    rows: list[Row]
    total: int
    blocks: list[dict] = field(default_factory=list)   # above the rows: figures, what is missing


# ------------------------------------------------------------ what is done

LINE, LINES, AMOUNT, CHOICE, TICK, DAY, TIME = "line", "lines", "amount", "choice", "tick", "day", "time"


@dataclass(frozen=True)
class Field:
    name: str
    label: Label
    kind: str = LINE
    required: bool = False
    value: str = ""                                # what it starts with; "1" for a tick that is set
    options: tuple[tuple[str, str], ...] = ()      # of a choice; a Label where the words are the portal's
    hint: str = ""                                 # a Label in the empty field
    most: int = 0                                  # the longest it may be; 0: 300, or TEXT for several lines

    def describe(self) -> dict:
        return {"name": self.name, "label": str(self.label), "kind": self.kind, "required": self.required, "value": self.value, "hint": str(self.hint),
                "options": [{"id": key, **cell(name)} for key, name in self.options]}

    def read(self, given: Any) -> Any:
        """What was filled in, as the portal reads it: words, True for a
        tick, a Decimal, a day, a moment - or None for what is left empty."""
        if self.kind == TICK:
            if given not in (None, True, False, "", "1", "0"):
                raise Refused(f"{self.label}: yes or no")
            if self.required and given not in (True, "1"):
                raise Refused(f"Tick this first: {self.label}", "missing")
            return given in (True, "1")
        if given is not None and not isinstance(given, str):
            raise Refused(f"{self.label}: words are expected")
        text = (given or "").replace("\r\n", "\n").strip()
        if "\0" in text:
            raise Refused(f"{self.label}: words are expected")
        most = self.most or (TEXT if self.kind == LINES else 300)
        if len(text) > most:
            raise Refused(f"{self.label}: {most} characters at most")
        if not text:
            if self.required:
                raise Refused(f"{self.label}: this is needed", "missing")
            return "" if self.kind in (LINE, LINES, CHOICE) else None
        if self.kind == CHOICE and text not in {key for key, _ in self.options}:
            raise Refused(f"{self.label}: choose one of the list")
        if self.kind == AMOUNT:
            return number(text, self.label)
        if self.kind == DAY:
            try:
                return dt.date.fromisoformat(text)
            except ValueError:
                raise Refused(f"{self.label}: a day as YYYY-MM-DD") from None
        if self.kind == TIME:
            return moment(text, self.label)
        return text


def number(text: str, label: str) -> Decimal:
    try:
        value = Decimal(text)
    except InvalidOperation:
        value = Decimal("NaN")
    if not value.is_finite() or abs(value) >= Decimal(10) ** 12:
        raise Refused(f"{label}: a number is expected")
    return value


def moment(text: str, label: str) -> dt.datetime:
    """A day and a time: with its zone, or else in the portal's."""
    try:
        value = dt.datetime.fromisoformat(text.replace("Z", "+00:00"))
    except ValueError:
        raise Refused(f"{label}: a day and a time as YYYY-MM-DD HH:MM") from None
    if not 2000 <= value.year <= 2200:
        raise Refused(f"{label}: that is no day of ours")
    return value if timezone.is_aware(value) else timezone.make_aware(value)


@dataclass
class Asked:
    """What an act is done with: who, on what, and what they filled in."""

    user: Any
    subject: Any
    values: dict[str, Any]
    version: str = ""       # of the sheet that was looked at
    address: str = ""       # where the operator is, for what is counted by it

    def __getitem__(self, name: str) -> Any:
        return self.values[name]


@dataclass(frozen=True)
class Done:
    """What an act answers when there is more than a word to it: blocks that
    are shown now and are in no sheet - a sealed name that was opened - or a
    letter to print, whose code is never shown again."""

    said: Label | str
    shown: tuple[dict, ...] = ()
    letter: dict | None = None


@dataclass(frozen=True)
class Act:
    do: str                                        # its name for a program
    name: Label                                    # what its button says
    run: Callable[[Asked], "Label | str | Done | None"]   # does it; answers what to say then
    needs: str                                     # the permission (accounts/roles.py)
    fields: tuple[Field, ...] = ()
    intro: str = ""                                # a Label: what happens then, before somebody presses it
    tone: str = ""                                 # main, danger, or none
    again: bool = False                            # asks for the operator's second factor once more

    def describe(self) -> dict:
        return {"do": self.do, "name": str(self.name), "intro": str(self.intro), "tone": self.tone, "code": self.again, "fields": [f.describe() for f in self.fields]}


class Kind:
    """One sort of thing on the desk. A subclass says where it belongs and
    answers the four questions below; what it leaves out it does not have."""

    kind = ""                                      # its name in an address
    area: str | tuple[str, ...] = ""               # who reads it; of several, whoever opens one of them
    name = Label("")                               # the list's title
    filters: tuple[tuple[str, str], ...] = ()      # of the list: the first is what it opens with
    searches = False                               # whether the list looks for words

    @property
    def areas(self) -> tuple[str, ...]:
        return (self.area,) if isinstance(self.area, str) else self.area

    def on(self) -> bool:
        """Whether this portal has it at all."""
        return True

    def listing(self, user, state: str, words: str, offset: int, limit: int) -> Listing | None:
        return None

    def find(self, pk: str) -> Any | None:
        return None

    def sheet(self, user, subject) -> Sheet:
        raise NotImplementedError

    def acts(self, user, subject) -> list[Act]:
        """What may be done: with `subject` None, from the list."""
        return []


KINDS: dict[str, Kind] = {}


def kind(made: type[Kind]) -> type[Kind]:
    """Puts a kind on the desk."""
    KINDS[made.kind] = made()
    return made


def offered(of: Kind, user, subject) -> list[Act]:
    """What this operator may do there now."""
    return [act for act in of.acts(user, subject) if user.may(act.needs)]


def read(act: Act, given: Any) -> dict[str, Any]:
    if given is not None and not isinstance(given, dict):
        raise Refused("fields is an object of what was filled in", "bad_request")
    given = given or {}
    unknown = set(given) - {f.name for f in act.fields}
    if unknown:
        raise Refused(f"There is no such field: {', '.join(sorted(map(str, unknown)))}", "bad_request")
    return {f.name: f.read(given.get(f.name)) for f in act.fields}


def describe(of: Kind, user, subject, pk: str) -> dict:
    sheet = of.sheet(user, subject)
    return {"kind": of.kind, "id": pk, "area": of.areas[0], "title": cell(sheet.title), "about": cell(sheet.about), "badges": sheet.badges, "version": sheet.version, "page": sheet.page,
            "blocks": [block for block in sheet.blocks if block is not None], "acts": [act.describe() for act in offered(of, user, subject)]}


def describe_list(of: Kind, user, state: str | None, words: str, offset: int, limit: int) -> dict:
    """`state` is one of the filters' ids ("" may be one: everything); None, or one there is not, is the first."""
    chosen = state if state in dict(of.filters) else (of.filters[0][0] if of.filters else "")
    found = of.listing(user, chosen, words if of.searches else "", offset, min(limit, MOST))
    return {"kind": of.kind, "area": of.areas[0], "name": str(of.name), "filters": [{"id": key, **cell(name)} for key, name in of.filters], "filter": chosen, "searches": of.searches,
            "rows": [{"id": row.id, "title": cell(row.title), "line": [cell(part) for part in row.line if part not in (None, "")], "badges": row.badges} for row in found.rows],
            "total": found.total, "blocks": found.blocks, "acts": [act.describe() for act in offered(of, user, None)]}
