"""A code by post. It goes to the address an operator read in the official
record - the application has no field for one - so whoever enters it has the
organisation's own letter box.

The code is made when the letter is printed and stands on the paper alone:
here is only its hash, keyed with the portal's secret and the case it is for.
Printing again makes another code, and the one before is worth nothing.

It works once, for LETTER_DAYS (60), for its own case; LETTER_TRIES (5) wrong
ones end it.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
import hmac
import secrets

from django.conf import settings
from django.utils import timezone

from .. import constants
from ..models import LETTERS, Letter, Proof
from .base import Answer, Method

LENGTH = 10   # 31^10, and five tries


def _hash(case, code: str) -> str:
    return hmac.new(settings.SECRET_KEY.encode(), f"ultraverify letter {case.public_id} {code}".encode(), hashlib.sha256).hexdigest()


def typed(code: str) -> str:
    """A code as it was typed: the hyphens and the capitals are for the eye."""
    return "".join(c for c in (code or "").lower() if c.isalnum())[:64]


def live(case) -> Letter | None:
    letter = case.letters.first()
    return letter if letter is not None and letter.live else None


def void(case) -> None:
    case.letters.filter(used_at__isnull=True, void_at__isnull=True).update(void_at=timezone.now())


def make(case, address: str, operator) -> tuple[Letter, str]:
    """A new letter to the record's address, and the code to print on it."""
    void(case)
    code = "".join(secrets.choice(LETTERS) for _ in range(LENGTH))
    now = timezone.now()
    letter = Letter.objects.create(case=case, address=address, code_hash=_hash(case, code), by=operator.pk, created=now,
                                   expires=now + dt.timedelta(days=constants.LETTER_DAYS))
    shown = code.upper()
    return letter, f"{shown[:4]}-{shown[4:7]}-{shown[7:]}"


class LetterMethod(Method):
    key, name, gives = "letter", "A code by post", Proof.ADDRESS

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        """The code from the letter. Every wrong one is counted."""
        letter = live(case)
        if letter is None:
            return Answer(False, "No letter is on its way whose code could be entered. Ask for a new one.")
        letter = Letter.objects.select_for_update().get(pk=letter.pk)
        if not letter.live:   # somebody else was faster
            return Answer(False, "That letter's code is used or has run out. Ask for a new letter.")
        if not hmac.compare_digest(letter.code_hash, _hash(case, typed(given.get("code", "")))):
            letter.tries += 1
            letter.save(update_fields=["tries"])
            left = constants.LETTER_TRIES - letter.tries
            return Answer(False, f"That is not the code in the letter. {left} more {'try' if left == 1 else 'tries'}." if left
                          else "That is not the code in the letter, and it was the last try: this code is dead. Ask for a new letter.")
        letter.used_at = timezone.now()
        letter.save(update_fields=["used_at"])
        return Answer(True, "The code is right.", {"address": letter.address, "letter": letter.pk})
