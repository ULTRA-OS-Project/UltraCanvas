"""What a method is: one way to establish one thing.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
from dataclasses import dataclass, field


@dataclass
class Answer:
    """What a method found. `ok` is True (it proves it), False (it does
    not), or None (there was no answer: nothing changes, and it is tried
    again). Only True makes a proof, and no answer ever refuses anybody."""

    ok: bool | None
    text: str = ""                            # for whoever asked
    facts: dict = field(default_factory=dict)  # plain, kept with the proof
    until: dt.date | None = None
    strength: str = ""
    person: dict | None = None                # a name and a birthday: sealed, never plain


class Method:
    key = ""
    name = ""
    gives = ""        # the kind of proof (models.Proof)

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        raise NotImplementedError

    def again(self, organisation) -> Answer | None:
        """What the portal looks up again by itself before the proof ends;
        None: this method needs a person."""
        return None


def months_from(day: dt.date, months: int) -> dt.date:
    """The same day so many months later; the month's last when it has none."""
    year, month = divmod(day.year * 12 + day.month - 1 + months, 12)
    for last in (day.day, 30, 29, 28):
        try:
            return dt.date(year, month + 1, last)
        except ValueError:
            continue
    raise AssertionError("every month has 28 days")
