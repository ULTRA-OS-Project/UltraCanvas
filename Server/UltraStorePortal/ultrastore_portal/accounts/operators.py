"""The team's applications signing an operator in.

A desktop application of the team's - UltraFeedback Admin - holds no
browser session: it sends the operator's email and password (and the second
factor, when the account has one) to `POST /v1/operators/signin`
(api/operators.py) and gets a token, which it sends as its bearer from then
on. The token is 32 random bytes, kept here as its hash (OperatorSession),
good for OPERATOR_SESSION_HOURS and until it is signed out, the password
changes or the account stops being an operator's. It names the account and
nothing else: the roles are read from the account at every call (roles.py).
Every operator needs the second factor (`factor_missing`): without it, once
its time is over, neither a sign-in nor a session opens anything.

Only an operator's account signs in this way - a confirmed address,
`is_staff`. Everybody else signs in to a service through the account's
OpenID Connect provider (identity/provider.py), where no application sees a
password.
"""

from __future__ import annotations

import datetime as dt
import hashlib
import secrets

from django.conf import settings
from django.contrib.auth import authenticate
from django.utils import timezone

from ..feedback.constants import TEAM_NAME
from ..identity import hosts
from . import shield, two_factor
from .models import OperatorSession, User
from .roles import opened, reading

__all__ = ["Refused", "again", "sign_in", "operator_of", "sign_out", "describe", "factor_missing", "factor_due", "factor_address", "opens"]


class Refused(Exception):
    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


def _hash(token: str) -> str:
    return hashlib.sha256(token.encode()).hexdigest()


def factor_missing(user) -> bool:
    """Whether this operator has to set the second factor up before anything
    else: every operator needs one, OPERATOR_TWO_FACTOR_DAYS after they
    became one. Who turns it off later, or lost it, is there at once."""
    due = user.second_factor_due
    return bool(user.is_staff and due is not None and due <= timezone.localdate() and not two_factor.is_on(user))


def factor_due(user):
    """The day by which this operator has to turn the second factor on, or
    None: it is on, or they are no operator."""
    return user.second_factor_due if user.is_staff and not two_factor.is_on(user) else None


def factor_address() -> str:
    """The page where the second factor is set up, at the account's address."""
    return hosts.account_url("account:two_factor")


def opens(user, *areas: str) -> bool:
    """Whether one of the user's roles opens one of these areas (roles.py)."""
    may = user.permissions
    return any(reading(area) in may for area in areas)


def sign_in(request, email: str, password: str, code: str = "", application: str = "") -> tuple[str, User]:
    """The token of a new session and the operator it is. Refused: the
    email or the password is wrong (401 bad_credentials - also for an
    account that is closed or not confirmed, which says nothing to a
    stranger), the account is not an operator's (403 forbidden; only
    somebody who knows its password learns that), the second factor is
    missing or wrong (401 two_factor_required), or it has to be set up
    first (403 two_factor_missing)."""
    user = authenticate(request, username=(email or "").strip().lower(), password=password or "")
    if user is None or not user.email_verified:
        raise Refused(401, "bad_credentials", "The email or the password is wrong")
    if not user.role:
        raise Refused(403, "forbidden", "This account is not one of the team's")
    if two_factor.asked_at_sign_in(user) and not two_factor.check(user, code):
        raise Refused(401, "two_factor_required", "The six-digit code from your authenticator app, or a recovery code")
    if factor_missing(user):
        raise Refused(403, "two_factor_missing", f"Every operator needs two-factor sign-in. Turn it on at {factor_address()}, then sign in here")
    token = secrets.token_urlsafe(32)
    now = timezone.now()
    OperatorSession.objects.create(user=user, token_hash=_hash(token), application=" ".join(application.split())[:80], created=now,
                                   expires=now + dt.timedelta(hours=settings.OPERATOR_SESSION_HOURS))
    user.last_login = now
    user.save(update_fields=["last_login"])
    return token, user


def operator_of(token: str) -> User | None:
    """The operator a session's token is, while the session lasts and the
    account is an operator's."""
    if not token:
        return None
    session = OperatorSession.objects.select_related("user").filter(token_hash=_hash(token), ended__isnull=True, expires__gt=timezone.now()).first()
    return session.user if session is not None and session.user.roles and not factor_missing(session.user) else None


def sign_out(token: str) -> bool:
    return bool(token) and OperatorSession.objects.filter(token_hash=_hash(token), ended__isnull=True).update(ended=timezone.now()) > 0


def again(user: User, code: str, address: str, *, needed: bool = False) -> None:
    """What cannot be undone asks for the second factor once more: a session
    somebody walked away from must not be enough. An operator whose days to
    set it up are still running has none to ask for, which is good enough
    but where it is `needed`. Refused is answered, not raised again, by a
    caller in a transaction: the count of wrong codes would go with it."""
    if not two_factor.is_on(user):
        if needed:
            raise Refused(403, "two_factor_missing", f"This needs your own two-factor sign-in. Turn it on at {factor_address()}")
        return
    if shield.tries("operator-code", str(user.pk), address, 10, shield.QUARTER):
        raise Refused(429, "too_many", "Too many attempts. Wait fifteen minutes and try again")
    if not two_factor.check(user, code):
        if code.strip():
            raise Refused(401, "two_factor_required", "That code is not good. Each is good once: wait for the next one your authenticator app shows, or take another recovery code")
        raise Refused(401, "two_factor_required", "This cannot be undone: the six-digit code your authenticator app shows now, or a recovery code. A code is good once - after a sign-in wait for the next one")


def describe(user: User) -> dict:
    """An operator as the applications read one. `role` is the roles in
    words, for the applications from before an operator could have several."""
    factor = two_factor.is_on(user)
    return {"id": str(user.pk), "email": user.email, "name": user.name or user.email, "shown_name": user.shown_to_people or TEAM_NAME,
            "role": user.role, "roles": user.roles, "permissions": sorted(user.permissions), "areas": opened(user.roles),
            "two_factor": factor, "two_factor_due": "" if factor or user.second_factor_due is None else user.second_factor_due.isoformat()}
