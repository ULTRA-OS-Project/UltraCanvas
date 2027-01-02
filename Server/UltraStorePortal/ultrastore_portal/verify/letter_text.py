"""What UltraVerify's letter says, for whoever prints it: the operator's page
in the browser (templates/operator/verify_letter.html) and the desk of
UltraAdminSupport (desk/checks.py). In German to German speaking countries,
with a line in English; in English to all others.

The code is on the paper and nowhere else: what is built here is shown once
and kept by nobody.
"""

from __future__ import annotations

from dataclasses import dataclass

from django.conf import settings
from django.utils import timezone

from .. import qr
from ..identity import hosts
from .models import Case, Letter

GERMAN = {"DE", "AT", "CH", "LI", "LU"}
MONTHS = ("January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December")


@dataclass(frozen=True)
class LetterText:
    language: str                         # de or en
    sender: str
    sender_address: str
    address: str                          # where it goes: the name and the address of the record, line by line
    date: str
    title: str
    before: tuple[str, ...]               # paragraphs before the code
    code: str
    after: tuple[tuple[str, str], ...]    # and after it: what stands out, and the rest
    small: tuple[str, str]                # the line in English under a German letter, or nothing
    url: str                              # the page the code is entered on
    modules: list[list[bool]]             # its QR code, True is dark
    signed: str


def _day(moment, german: bool) -> str:
    day = timezone.localtime(moment).date() if hasattr(moment, "hour") else moment
    return f"{day:%d.%m.%Y}" if german else f"{day.day} {MONTHS[day.month - 1]} {day.year}"


def _to(name: str, address: str) -> str:
    """The address on the envelope: the organisation's name over it, unless the
    operator wrote the name down with the address. Without it a letter to a
    house with ten firms comes back."""
    first = address.partition("\n")[0]
    return address if first.casefold().startswith(name.casefold()) else f"{name}\n{address}"


def compose(case: Case, letter: Letter, code: str) -> LetterText:
    name, support, german = case.organisation.record.facts["name"], settings.SUPPORT_EMAIL, case.organisation.country in GERMAN
    until, url = _day(letter.expires, german), hosts.verify_url("case", case.public_id)
    if german:
        title = f"Ihr Bestätigungscode für {name}"
        before = ("Guten Tag,",
                  f"jemand hat bei uns beantragt, {name} auf der Plattform ULTRA OS als echt bestätigen zu lassen. Damit das nur mit Ihrem Wissen geschieht, schicken wir diesen Code an die Anschrift, "
                  "die im amtlichen Verzeichnis steht:")
        after = (("Wenn der Antrag von Ihnen kommt:", f"Geben Sie den Code auf der Seite Ihres Antrags ein. Er gilt bis zum {until}."),
                 ("Wenn Sie nichts davon wissen:", f"Geben Sie den Code niemandem, auch nicht am Telefon. Ohne ihn wird nichts bestätigt. Schreiben Sie uns bitte: {support}"))
        small = ("In English:", f"Somebody asked us to confirm {name} on the ULTRA OS platform. If that was you, enter the code above on the page of your check by {_day(letter.expires, False)}. "
                                f"If you know nothing of it, give the code to nobody and write to {support}: without the code nothing is confirmed.")
    else:
        title = f"Your code to confirm {name}"
        before = ("Hello,", f"somebody asked us to confirm {name} on the ULTRA OS platform as genuine. So that this happens only with your knowledge, we send this code to the address in the official record:")
        after = (("If it was you:", f"enter the code on the page of your check. It is good until {until}."),
                 ("If you know nothing of it:", f"give the code to nobody, not on the telephone either. Without it nothing is confirmed. Please write to us: {support}"))
        small = ("", "")
    return LetterText(language="de" if german else "en", sender=settings.SELLER_NAME, sender_address=", ".join(filter(None, map(str.strip, settings.SELLER_ADDRESS.splitlines()))),
                      address=_to(name, letter.address), date=_day(timezone.localdate(), german), title=title, before=before, code=code, after=after, small=small, url=url, modules=qr.encode(url), signed="UltraVerify")
