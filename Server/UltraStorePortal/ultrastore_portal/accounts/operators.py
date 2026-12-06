"""The team's applications signing an operator in.

A desktop application of the team's - UltraFeedback Admin - holds no
browser session: it sends the operator's email and password (and the second
factor, when the account has one) to `POST /v1/operators/signin`
(api/operators.py) and gets a token, which it sends as its bearer from then
on. The token is 32 random bytes, kept here as its hash (OperatorSession),
good for OPERATOR_SESSION_HOURS and until it is signed out, the password
changes or the account stops being an operator's. It names the account and
nothing else: the role is read from the account at every call (roles.py).

Only an operator's account signs in this way - a confirmed address,
`is_staff`. Everybody else signs in to a service through the account's
OpenID Connect provider (identity/provider.py), where no application sees a
password.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
import secrets

from django.conf import settings
from django.contrib.auth import authenticate
from django.utils import timezone

from . import two_factor
from .models import OperatorSession, User
from .roles import PERMISSIONS, allowed

__all__ = ["Refused", "sign_in", "operator_of", "sign_out", "describe", "allowed"]


class Refused(Exception):
    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


def _hash(token: str) -> str:
    return hashlib.sha256(token.encode()).hexdigest()


def sign_in(request, email: str, password: str, code: str = "") -> tuple[str, User]:
    """The token of a new session and the operator it is. Refused: the
    email or the password is wrong (401 bad_credentials - also for an
    account that is closed or not confirmed, which says nothing to a
    stranger), the account is not an operator's (403 forbidden; only
    somebody who knows its password learns that), or the second factor is
    missing or wrong (401 two_factor_required)."""
    user = authenticate(request, username=(email or "").strip().lower(), password=password or "")
    if user is None or not user.email_verified:
        raise Refused(401, "bad_credentials", "The email or the password is wrong")
    if not user.role:
        raise Refused(403, "forbidden", "This account is not one of the team's")
    if two_factor.is_on(user) and not two_factor.check(user, code):
        raise Refused(401, "two_factor_required", "The six-digit code from your authenticator app, or a recovery code")
    token = secrets.token_urlsafe(32)
    now = timezone.now()
    OperatorSession.objects.create(user=user, token_hash=_hash(token), created=now, expires=now + dt.timedelta(hours=settings.OPERATOR_SESSION_HOURS))
    user.last_login = now
    user.save(update_fields=["last_login"])
    return token, user


def operator_of(token: str) -> User | None:
    """The operator a session's token is, while the session lasts and the
    account is an operator's."""
    if not token:
        return None
    session = OperatorSession.objects.select_related("user").filter(token_hash=_hash(token), ended__isnull=True, expires__gt=timezone.now()).first()
    return session.user if session is not None and session.user.role else None


def sign_out(token: str) -> bool:
    return bool(token) and OperatorSession.objects.filter(token_hash=_hash(token), ended__isnull=True).update(ended=timezone.now()) > 0


def describe(user: User) -> dict:
    """An operator as the applications read one."""
    return {"id": str(user.pk), "email": user.email, "name": user.name or user.email, "role": user.role,
            "permissions": sorted(PERMISSIONS.get(user.role, ())), "two_factor": two_factor.is_on(user)}
