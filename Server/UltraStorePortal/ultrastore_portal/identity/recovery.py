"""Recovery keys: what lets a person back into an application whose data
only they can open.

UltraAuthenticator's vault is encrypted with a key derived from the master
password, so nobody else can reset that password. What the application can
do is make a **recovery key** and split it: half stays in its own file,
half is left here, with the account. On the day the password is forgotten
the application asks for a code to be mailed to the account's verified
address, and the account releases its half for that code. Neither half
opens anything alone: the account never sees the file, and the file never
holds the account's half.

    add            an application's half, sealed and kept (a signed-in person)
    remove         taken off the account: no code releases it again
    find           the key an id names, and whose it is (anyone holding the id)
    channels       where a code can be sent, masked
    send_code      a six-digit code, mailed
    release        the half, for that code

The half is sealed with the service's escrow key (ESCROW_KEY, AES-256-GCM,
the key's id and its owner as associated data): the escrow key is in no
database, so a copy of the database holds nothing usable. Every key kept
and every release is mailed to the person and written to the audit log.

What limits guessing: a code is six digits, good for RECOVERY_CODE_MINUTES
and for five tries, for the one key it was asked for; an account is sent
one a minute and RECOVERY_CODES_PER_DAY a day, over all its keys.

Version: 0.5.0
"""

from __future__ import annotations

import hashlib
import logging
import secrets
from datetime import timedelta

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from django.conf import settings
from django.core.mail import send_mail
from django.db import transaction
from django.template.loader import render_to_string
from django.utils import timezone

from ..store.services import audit
from . import hosts
from .models import RecoveryCode, RecoveryKey

log = logging.getLogger(__name__)

SECRET_BYTES = 32
MAX_KEYS = 20
MAX_ATTEMPTS = 5
CODE_INTERVAL = 60


class RecoveryError(Exception):
    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


# -- sealing --------------------------------------------------------------------

def _escrow_key() -> bytes:
    if not settings.ESCROW_KEY:
        raise RecoveryError(503, "not_configured", "The account has no escrow key: recovery keys cannot be kept")
    return bytes.fromhex(settings.ESCROW_KEY)


def _bound_to(key_id: str, user_id: int) -> bytes:
    return f"{key_id}\n{user_id}".encode()


def seal(key_id: str, user_id: int, secret: bytes) -> str:
    nonce = secrets.token_bytes(12)
    return "g1$" + nonce.hex() + "$" + AESGCM(_escrow_key()).encrypt(nonce, secret, _bound_to(key_id, user_id)).hex()


def unseal(key_id: str, user_id: int, sealed: str) -> bytes | None:
    """The half as it was handed in; None when it was sealed with another
    escrow key, for another id or owner, or is not a sealed value at all."""
    try:
        kind, nonce, body = sealed.split("$")
        if kind != "g1":
            return None
        return AESGCM(_escrow_key()).decrypt(bytes.fromhex(nonce), bytes.fromhex(body), _bound_to(key_id, user_id))
    except (ValueError, InvalidTag):
        return None


# -- what is told ----------------------------------------------------------------

def mask_email(email: str) -> str:
    """an***@example.org: where a code is going, without the address."""
    name, _, domain = email.partition("@")
    return (name[:2] + "***@" + domain) if domain else "***"


def channels(user) -> list[dict]:
    """Where a code for this person's keys can be sent."""
    return [{"channel": "email", "to": mask_email(user.email)}] if user.email_verified else []


def public(key: RecoveryKey) -> dict:
    """A recovery key as its owner sees it. Never the half itself."""
    return {"id": key.key_id, "app": key.app, "label": key.label, "created_at": key.created.isoformat(timespec="seconds"),
            "released_at": key.released_at.isoformat(timespec="seconds") if key.released_at else "", "releases": key.releases}


def keys_of(user) -> list[RecoveryKey]:
    return list(RecoveryKey.objects.filter(user=user))


def _what(key: RecoveryKey) -> str:
    return f"the recovery key of {key.app}" + (f" ({key.label})" if key.label else "")


def _mail(user, template: str, subject: str, **context) -> None:
    body = render_to_string(f"mail/{template}", {"user": user, "brand": hosts.brand(), "account": hosts.account_url("profile"), **context})
    send_mail(f"{hosts.brand()}: {subject}", body, None, [user.email])


def _tell(user, template: str, subject: str, **context) -> None:
    """A mail that reports what already happened: if it cannot be sent, what
    happened still did, and the audit log has it."""
    try:
        _mail(user, template, subject, **context)
    except Exception:   # noqa: BLE001 - the mail server, whatever it says
        log.exception("The mail about a recovery key could not be sent to account %s", user.pk)


# -- a signed-in person ----------------------------------------------------------

@transaction.atomic
def add(user, app: str, label: str, secret_hex: str) -> RecoveryKey:
    app, label = " ".join(str(app or "").split())[:64], " ".join(str(label or "").split())[:120]
    if not app:
        raise RecoveryError(400, "bad_request", "A recovery key names the application it is for")
    try:
        secret = bytes.fromhex(str(secret_hex or ""))
        if len(secret) != SECRET_BYTES:
            raise ValueError
    except ValueError:
        raise RecoveryError(400, "bad_secret", "The recovery key is 32 bytes as 64 hex digits") from None
    _escrow_key()   # before anything is counted or written
    if not user.email_verified:
        raise RecoveryError(409, "email_not_verified", "Confirm the account's email address first: a recovery key is released by a code sent there")
    # Counted with the person's row locked: two applications storing at once
    # would otherwise both be the twentieth.
    type(user).objects.select_for_update().get(pk=user.pk)
    if RecoveryKey.objects.filter(user=user).count() >= MAX_KEYS:
        raise RecoveryError(409, "too_many", "This account holds as many recovery keys as it may: remove one first")
    key = RecoveryKey(user=user, app=app, label=label)
    key.sealed = seal(key.key_id, user.pk, secret)
    key.save()
    audit(user, "recovery_key.add", "account", str(user.pk), key=key.key_id, app=app)
    transaction.on_commit(lambda: _tell(user, "recovery_key_added.txt", f"a recovery key was stored for {app}", key=key))
    return key


def remove(user, key_id: str) -> bool:
    """Taken off the account by its owner. False when it is not theirs."""
    key = RecoveryKey.objects.filter(user=user, key_id=key_id).first()
    if key is None:
        return False
    key.delete()   # with its codes
    audit(user, "recovery_key.remove", "account", str(user.pk), key=key_id, app=key.app)
    return True


# -- anyone holding a key's id ------------------------------------------------------

def find(key_id: str) -> RecoveryKey:
    key = RecoveryKey.objects.select_related("user").filter(key_id=key_id).first()
    if key is None or key.user.erased_at:
        raise RecoveryError(404, "no_such_key", "No such recovery key: it was removed, or the account is gone")
    if not key.user.is_active:
        raise RecoveryError(403, "account_closed", "The account this recovery key belongs to is closed")
    return key


def send_code(key: RecoveryKey, channel: str) -> dict:
    """A code to the owner, for this key. The limits are the account's, over
    every key it holds: whoever has one vault file must not be able to mail
    its owner all day by asking about another."""
    user = key.user
    offered = {entry["channel"]: entry["to"] for entry in channels(user)}
    if channel not in offered:
        raise RecoveryError(400, "bad_channel", "A code goes to the account's verified email address")
    _escrow_key()
    now = timezone.now()
    with transaction.atomic():
        type(user).objects.select_for_update().get(pk=user.pk)
        sent = RecoveryCode.objects.filter(user=user)
        if sent.filter(created__gt=now - timedelta(seconds=CODE_INTERVAL)).exists():
            raise RecoveryError(429, "code_sent", "A code went out a moment ago: wait a minute before asking for another")
        if sent.filter(created__gt=now - timedelta(days=1)).count() >= settings.RECOVERY_CODES_PER_DAY:
            raise RecoveryError(429, "too_many_codes", "Too many recovery codes today: try again tomorrow")
        # One code is live at a time: asking again ends the one before.
        sent.filter(used__isnull=True).update(used=now)
        code, salt = f"{secrets.randbelow(10 ** 6):06d}", secrets.token_hex(8)
        row = RecoveryCode.objects.create(key=key, user=user, code_hash=_hash(code, salt), salt=salt, created=now,
                                          expires=now + timedelta(minutes=settings.RECOVERY_CODE_MINUTES))
    try:
        _mail(user, "recovery_code.txt", f"your code to recover {key.app}", key=key, what=_what(key), code=code, minutes=settings.RECOVERY_CODE_MINUTES)
    except Exception:   # noqa: BLE001 - the mail server, whatever it says
        log.exception("A recovery code could not be mailed to account %s", user.pk)
        row.delete()   # a code nobody was sent is not one of the day's
        raise RecoveryError(503, "mail_failed", "The code could not be mailed: try again in a while") from None
    return {"sent": True, "channel": channel, "to": offered[channel]}


def _hash(code: str, salt: str) -> str:
    return hashlib.sha256(f"{salt}:{code}".encode()).hexdigest()


def release(key: RecoveryKey, code: str) -> bytes:
    """The account's half, for the code that was mailed for this key. A wrong
    code is counted against the live one; five spend it."""
    _escrow_key()
    wrong = RecoveryError(400, "bad_code", "The code is wrong or has run out: ask for a new one")
    now = timezone.now()
    with transaction.atomic():
        row = RecoveryCode.objects.select_for_update().filter(user=key.user, used__isnull=True).order_by("-id").first()
        if row is None or row.key_id != key.pk or row.expires < now or row.attempts >= MAX_ATTEMPTS:
            raise wrong
        if not secrets.compare_digest(row.code_hash, _hash("".join(str(code or "").split()), row.salt)):
            row.attempts += 1
            row.save(update_fields=["attempts"])
            failed = True
        else:
            row.used = now
            row.save(update_fields=["used"])
            failed = False
    if failed:   # outside the transaction: the count is kept
        raise wrong
    secret = unseal(key.key_id, key.user_id, key.sealed)
    if secret is None:
        raise RecoveryError(500, "unreadable", "The recovery key could not be opened with the account's escrow key")
    key.released_at, key.releases = now, key.releases + 1
    key.save(update_fields=["released_at", "releases"])
    audit(None, "recovery_key.release", "account", str(key.user_id), key=key.key_id, app=key.app)
    _tell(key.user, "recovery_key_released.txt", f"the recovery key of {key.app} was released", key=key, what=_what(key))
    return secret


def erase(user) -> None:
    """An erased account keeps nothing (accounts/closure.py)."""
    RecoveryKey.objects.filter(user=user).delete()


def cleanup() -> int:
    """Codes of no more use, removed: the day's count needs one day of them."""
    removed, _ = RecoveryCode.objects.filter(created__lt=timezone.now() - timedelta(days=2)).delete()
    return removed
