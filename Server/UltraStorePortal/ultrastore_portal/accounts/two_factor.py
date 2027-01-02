"""An account's second factor: an authenticator app (totp.py) and eight
recovery codes for the day the phone is gone.

Setting it up makes a secret the account's page shows once, as text and as
a picture for the app's camera; the first code from the app turns it on and
answers the recovery codes, shown once and kept as hashes. From then on a
sign-in with the password wants the app's six digits, or a recovery code,
which is used up - at the portal's sign-in page and at the sign-in of the
team's applications (operators.py). A code is taken once: the time step of
the last one is kept.

Somebody who lost both the app and the codes asks for help: two operators
take it off, three days after the person was told (factor_removal.py).
"""

from __future__ import annotations

from django.db import transaction
from django.utils import timezone

from . import totp
from .models import TwoFactor


def of(user) -> TwoFactor | None:
    return TwoFactor.objects.filter(user=user).first()


def asked_at_sign_in(user) -> bool:
    """Whether this sign-in needs the code. One whose removal is due is
    taken off first, so that nobody waits for the daily maintenance."""
    from . import factor_removal   # it uses this module

    factor_removal.carry_out_due(user)
    return is_on(user)


def is_on(user) -> bool:
    return TwoFactor.objects.filter(user=user, enabled_at__isnull=False).exists()


@transaction.atomic
def begin(user) -> TwoFactor | None:
    """A new secret for an account whose second factor is not on - setting
    up again replaces a secret that was never confirmed. None when it is on:
    it is turned off first."""
    record = TwoFactor.objects.select_for_update().filter(user=user).first()
    if record is not None and record.enabled_at:
        return None
    record = record or TwoFactor(user=user)
    record.secret, record.recovery, record.last_step = totp.new_totp_secret(), [], 0
    record.save()
    return record


def otpauth_url(record: TwoFactor, issuer: str) -> str:
    return totp.otpauth_url(record.secret, record.user.email, issuer=issuer)


def _take(record: TwoFactor, code: str) -> bool:
    """The app's code, once."""
    step = totp.matching_step(record.secret, code)
    if step is None or step <= record.last_step:
        return False
    record.last_step = step
    record.save(update_fields=["last_step"])
    return True


def _new_codes(record: TwoFactor) -> list[str]:
    codes = totp.new_recovery_codes()
    record.recovery = [totp.hash_recovery(code) for code in codes]
    return codes


@transaction.atomic
def turn_on(user, code: str) -> list[str] | None:
    """The first code from the app turns the second factor on: the
    recovery codes, or None when the code is not the app's."""
    record = TwoFactor.objects.select_for_update().filter(user=user, enabled_at__isnull=True).first()
    if record is None or not _take(record, code):
        return None
    codes = _new_codes(record)
    record.enabled_at = timezone.now()
    record.save(update_fields=["recovery", "enabled_at"])
    return codes


@transaction.atomic
def check(user, code: str) -> bool:
    """Whether `code` is the second factor of an account that has one: the
    app's six digits, or a recovery code, which is then used up."""
    record = TwoFactor.objects.select_for_update().filter(user=user, enabled_at__isnull=False).first()
    code = "".join((code or "").split())
    if record is None or not code:
        return False
    if len(code) == 6 and code.isdigit():
        good = _take(record, code)
    else:
        hashed = totp.hash_recovery(code)
        good = hashed in record.recovery
        if good:
            record.recovery = [kept for kept in record.recovery if kept != hashed]
            record.save(update_fields=["recovery"])
    if good:
        from . import factor_removal   # it uses this module

        factor_removal.has_it(user)
    return good


@transaction.atomic
def new_recovery_codes(user) -> list[str] | None:
    """A new set; the old codes are worth nothing from now on."""
    record = TwoFactor.objects.select_for_update().filter(user=user, enabled_at__isnull=False).first()
    if record is None:
        return None
    codes = _new_codes(record)
    record.save(update_fields=["recovery"])
    return codes


def turn_off(user) -> bool:
    return TwoFactor.objects.filter(user=user).delete()[0] > 0
