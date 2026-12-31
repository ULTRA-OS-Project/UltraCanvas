"""A video call: an operator sees the person and the document together, and
writes down what the document says. That is *met*.

Nothing of the call is recorded, and the document's number is not asked for:
there is no field for it anywhere. The name and the birthday are sealed; the
kind of document, its country and the day it ends stay readable.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt

from django.utils import timezone

from .. import constants
from ..models import Proof
from .base import Answer, Method, months_from


def years(day: dt.date, count: int) -> dt.date:
    return months_from(day, 12 * count)


def comes_of_age(birthday: dt.date) -> dt.date:
    """Somebody born on 29 February is an adult on 1 March."""
    year = birthday.year + constants.ADULT
    try:
        return birthday.replace(year=year)
    except ValueError:
        return dt.date(year, 3, 1)


class CallMethod(Method):
    key, name, gives = "call", "A video call", Proof.IDENTITY

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        """What the operator read: name, birthday, document, country, expires."""
        today = timezone.localdate()
        name, birthday, expires = " ".join(given["name"].split()), given["birthday"], given.get("expires")
        if not name:
            return Answer(False, "Write the name as the document has it.")
        if expires and expires < today:
            return Answer(False, "The document is no longer valid.")
        if birthday >= today or birthday.year < 1900:
            return Answer(False, "That is no birthday.")
        if comes_of_age(birthday) > today:
            return Answer(False, f"Whoever acts for an organisation or sells alone is {constants.ADULT} or older.")
        longest = years(today, constants.IDENTITY_YEARS)
        return Answer(True, "", {"document": given["document"], "country": given["country"].strip().upper(), "expires": expires.isoformat() if expires else ""},
                      until=min(expires, longest) if expires else longest, strength=Proof.MET, person={"name": name, "birthday": birthday.isoformat()})
