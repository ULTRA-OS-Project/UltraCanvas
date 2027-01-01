"""A telephone number: a code texted to it, entered here. It proves that the
number reaches the person, and nothing about who they are.

The number is not kept: a keyed hash of it, which tells whether it is the same
number, and its last two digits, by which the person knows it again.

Every text costs money and can be made to cost a lot of it, so few go to one
number in a day, few to one account in thirty days, and all of a day together
have an end (the settings the affiliate programme had them in).

Version: 0.2.0
"""

from __future__ import annotations

import datetime as dt
import hmac
import secrets

from django.conf import settings
from django.utils import timezone

from ... import texts
from .. import constants, seal
from ..models import PhoneCode, Proof
from .base import Answer, Method


class TooMany(Exception):
    """No text now: a limit is used up. Asking again changes nothing until it is not."""


def clean(number: str) -> str:
    """+491701234567, or "" for what is no number with its country's code."""
    number = "".join((number or "").split()).replace("-", "").replace("/", "").replace("(", "").replace(")", "")
    digits = number[1:]
    return number if number.startswith("+") and digits.isascii() and digits.isdigit() and 7 <= len(digits) <= 15 else ""


def _limits(account: int, number_hash: str) -> int:
    """Raises TooMany; else how many texts went out in the last day when that
    is all of them, and 0 otherwise."""
    now = timezone.now()
    today = PhoneCode.objects.filter(sent__gt=now - dt.timedelta(days=1))
    sent = today.count()
    if sent >= settings.TEXTS_PER_DAY:
        return sent
    if today.filter(number_hash=number_hash).count() >= settings.AFFILIATE_TEXTS_PER_NUMBER_PER_DAY:
        raise TooMany("Enough texts went to this number today. Try again tomorrow.")
    if PhoneCode.objects.filter(account=account, sent__gt=now - dt.timedelta(days=constants.TEXT_DAYS)).count() >= settings.AFFILIATE_TEXTS_PER_MONTH:
        raise TooMany("This month's texts are used up.")
    return 0


def make(account: int, number: str) -> tuple[PhoneCode | None, str, int]:
    """A code for the number, counted; the caller sends it. Without a row, all
    of a day's texts are used up, and the number says how many they were."""
    number_hash = seal.phone_hash(number)
    used_up = _limits(account, number_hash)
    if used_up:
        return None, "", used_up
    code = f"{secrets.randbelow(1_000_000):06d}"
    row = PhoneCode(account=account, number_hash=number_hash, ends=number[-2:], expires=timezone.now() + dt.timedelta(minutes=constants.PHONE_MINUTES))
    row.code_hash = seal.code_hash(row.seal_id, code)
    row.save()
    return row, code, 0


def send(number: str, code: str) -> None:
    texts.send_text(number, f"{code} is your code for ULTRA OS. It is good for {constants.PHONE_MINUTES} minutes.")


class PhoneMethod(Method):
    key, name, gives = "phone", "A code by text message", Proof.PHONE

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        """`given`: account, code. A try is counted in the row."""
        row = PhoneCode.objects.select_for_update().filter(account=given["account"]).order_by("-id").first()
        wrong = Answer(False, f"That is not the code, or it is older than {constants.PHONE_MINUTES} minutes. Ask for a new one.")
        if row is None or row.used_at is not None or row.expires < timezone.now() or row.tries >= constants.PHONE_TRIES:
            return wrong
        row.tries += 1
        if hmac.compare_digest(row.code_hash, seal.code_hash(row.seal_id, "".join((given["code"] or "").split()))):
            row.used_at = timezone.now()
        row.save(update_fields=["tries", "used_at"])
        return Answer(True, "", {"ends": row.ends, "number": row.number_hash}) if row.used_at else wrong
