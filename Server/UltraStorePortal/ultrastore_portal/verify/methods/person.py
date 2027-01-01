"""What an identity document says of a person, as an operator wrote it down:
the same for a document seen in a video call (call.py) and on a picture
(picture.py).

The name is in two parts - the first names and the surname - because a code
somebody shows has "Dana B." on it (show.py), and the mark beside a name needs
the surname in it (people.py). Both are sealed, with the birthday; the kind of
document, its country and the day it ends stay readable. The document's
number is not asked for: there is no field for it anywhere.

Version: 0.2.0
"""

from __future__ import annotations

import datetime as dt

from django.utils import timezone

from .. import constants
from .base import Answer, months_from


def years(day: dt.date, count: int) -> dt.date:
    return months_from(day, 12 * count)


def turns(birthday: dt.date, age: int) -> dt.date:
    """The day somebody is that old. Born on 29 February: the 1st of March."""
    try:
        return birthday.replace(year=birthday.year + age)
    except ValueError:
        return dt.date(birthday.year + age, 3, 1)


def old_enough(birthday: dt.date, today: dt.date) -> int:
    """The highest of the ages a service may ask for that they have reached; 0: none."""
    return max((age for age in constants.AGES if turns(birthday, age) <= today), default=0)


def full_name(person: dict) -> str:
    return " ".join(part for part in (person["first"], person["surname"]) if part)


def read(given: dict, strength: str, youngest: int) -> Answer:
    """`given`: first, surname, birthday, document, country, expires."""
    today = timezone.localdate()
    first, surname = (" ".join(given.get(key, "").split()) for key in ("first", "surname"))
    birthday, expires = given["birthday"], given.get("expires")
    if not surname:
        return Answer(False, "Write the name as the document has it. With a single name, it is the surname.")
    if expires and expires < today:
        return Answer(False, "The document is no longer valid.")
    if birthday >= today or birthday.year < 1900:
        return Answer(False, "That is no birthday.")
    if turns(birthday, youngest) > today:
        return Answer(False, f"Whoever acts for an organisation or sells alone is {constants.ADULT} or older." if youngest == constants.ADULT else
                      f"We check nobody who is younger than {youngest}, and ask no child for a document. Refuse the check and say so; nothing of it is kept.")
    longest = years(today, constants.IDENTITY_YEARS)
    return Answer(True, "", {"document": given["document"], "country": given["country"].strip().upper(), "expires": expires.isoformat() if expires else ""},
                  until=min(expires, longest) if expires else longest, strength=strength,
                  person={"first": first, "surname": surname, "birthday": birthday.isoformat()})
