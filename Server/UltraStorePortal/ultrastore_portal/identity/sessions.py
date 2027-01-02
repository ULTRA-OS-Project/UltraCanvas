"""A sign-in at the account, as a record.

Signing in at the account starts a SignIn; signing out there ends it. A
service that signs a person in through the account is told the sign-in's id
(the `sid` claim), and the store - which with two hosts is such a service
itself (sso.py) - checks on every request that the sign-in its session came
from has not ended: signing out at the account signs the store out too.

A browser can be signed in to several accounts at once, as with the large
mail services: one is the account the browser acts as (Django's session
user), the others wait beside it in the session (OTHERS), each with its own
sign-in record. Signing in as someone else adds an account instead of
ending the first one's sign-in; the chooser (web/account.py, `choose`)
switches between them without a password, because each of them gave theirs
here; signing out ends them all. An account waiting there is good only
while its sign-in record is - a new password, a closed account, a sign-out
elsewhere end it, and it is dropped the next time the list is read.
"""

from __future__ import annotations

import time
from datetime import datetime, timezone as utc

from django.contrib.auth import get_user_model, login, logout
from django.contrib.auth.signals import user_logged_in, user_logged_out
from django.dispatch import receiver
from django.shortcuts import redirect
from django.utils import timezone

from . import hosts
from .models import SignIn

SID, AUTH_TIME = "sso_sid", "auth_time"
# The other accounts signed in on this browser: [{"user", "sid", "auth_time"}].
# And when the person last picked one on the chooser.
OTHERS, CHOSEN = "sso_others", "account_chosen"
MAX_ACCOUNTS = 5
BACKEND = "django.contrib.auth.backends.ModelBackend"


def _at_the_account(request) -> bool:
    try:
        return request is not None and hosts.on_account_host(request)
    except KeyError:   # a request made up without a host (a test's login())
        return False


@receiver(user_logged_in)
def started(sender, request, user, **kwargs) -> None:
    """A sign-in at the account. The same person giving the password again
    in a session that is signed in (a service asked for it) is the same
    sign-in, a moment later - not a second one, which would leave the first
    without an end and everything hanging on it signed in for good."""
    if not _at_the_account(request):
        return
    # An account that was waiting beside another one comes back with the
    # sign-in it had (sign_in, switch): its record, and - when no password
    # was given now - the time it was.
    resumed, since = getattr(request, "_sign_in_resumed", ("", None))
    sid = resumed or request.session.get(SID)
    if not (sid and SignIn.objects.filter(sid=sid, user=user, ended__isnull=True).exists()):
        sid = SignIn.objects.create(user=user).sid
    request.session[SID] = sid
    request.session[AUTH_TIME] = since or time.time()   # to the fraction: "after the account asked" is decided by it


def end(sid: str) -> None:
    if sid:
        SignIn.objects.filter(sid=sid, ended__isnull=True).update(ended=timezone.now())


@receiver(user_logged_out)
def ended(sender, request, user, **kwargs) -> None:
    """Signing out at the account signs every account of this browser out."""
    if _at_the_account(request):
        end(request.session.get(SID, ""))
        for entry in request.session.get(OTHERS, []):
            end(entry.get("sid", ""))


# -- several accounts on one browser -------------------------------------------

def _good(entry) -> bool:
    return (isinstance(entry, dict) and bool(entry.get("sid")) and
            SignIn.objects.filter(sid=entry["sid"], user_id=entry.get("user"), ended__isnull=True, user__is_active=True).exists())


def others(request) -> list[dict]:
    """The accounts signed in on this browser beside the one it acts as,
    each still good; what is not is dropped from the session."""
    listed = request.session.get(OTHERS, [])
    me = request.user.pk if request.user.is_authenticated else None
    kept = [entry for entry in listed if _good(entry) and entry["user"] != me]
    if kept != listed:
        request.session[OTHERS] = kept
    return kept


def accounts(request) -> list[dict]:
    """Every account signed in on this browser, the one it acts as first:
    [{"user": User, "current": bool}]."""
    waiting = others(request)
    users = get_user_model().objects.in_bulk([entry["user"] for entry in waiting])
    listed = [{"user": request.user, "current": True}] if request.user.is_authenticated else []
    return listed + [{"user": users[entry["user"]], "current": False} for entry in waiting if entry["user"] in users]


def _with_current(request, waiting: list[dict]) -> list[dict]:
    """The waiting accounts, and the one the browser acts as now among them."""
    if not request.user.is_authenticated:
        return waiting
    sid, _ = current(request)
    # The time as the session has it, to the fraction: it is compared with
    # the moment a service's request was sent to the sign-in page.
    return waiting + [{"user": request.user.pk, "sid": sid, "auth_time": request.session[AUTH_TIME]}]


def sign_in(request, user, backend: str | None = None) -> None:
    """`user` signed in as the account this browser acts as - the password
    given, or the address just proven. Whoever was signed in here stays
    signed in beside them; an account that was waiting there comes back
    with its own sign-in record, as of now."""
    waiting = []
    if _at_the_account(request):
        waiting = others(request)
        if request.user.is_authenticated and request.user.pk != user.pk:
            waiting = _with_current(request, waiting)
    mine = next((entry for entry in waiting if entry["user"] == user.pk), None)
    waiting = [entry for entry in waiting if entry["user"] != user.pk]
    keep = MAX_ACCOUNTS - 1
    for entry in waiting[:-keep]:   # more than a browser keeps: the one waiting longest is signed out
        end(entry["sid"])
    waiting = waiting[-keep:]
    request._sign_in_resumed = (mine["sid"] if mine else "", None)
    login(request, user, backend=backend)   # a different person: the session starts afresh
    if waiting:
        request.session[OTHERS] = waiting


def switch(request, user_id, *, over: bool = False) -> bool:
    """The browser acts as another of its accounts from now on. No password:
    that account gave its own here, and its sign-in has not ended. Whether
    there was such an account. `over`: the sign-in of the one it acts as now
    has ended, so that one does not wait here: it signs in again."""
    waiting = others(request)
    chosen = next((entry for entry in waiting if str(entry["user"]) == str(user_id)), None)
    if chosen is None:
        return False
    user = get_user_model().objects.filter(pk=chosen["user"], is_active=True).first()
    if user is None:
        return False
    waiting = [entry for entry in waiting if entry is not chosen]
    if not over:
        waiting = _with_current(request, waiting)
    request._sign_in_resumed = (chosen["sid"], chosen["auth_time"])
    login(request, user, backend=BACKEND)
    request.session[OTHERS] = waiting
    return True


def drop(request, sid: str) -> bool:
    """One of the waiting accounts signed out (a service said so). Whether
    it was one of them."""
    waiting = request.session.get(OTHERS, [])
    kept = [entry for entry in waiting if entry.get("sid") != sid]
    if len(kept) == len(waiting):
        return False
    end(sid)
    request.session[OTHERS] = kept
    return True


def chose(request) -> None:
    """The person picked the account to go on with, now."""
    request.session[CHOSEN] = time.time()


def current(request) -> tuple[str, datetime]:
    """(sid, when the person signed in) of this session at the account. A
    session older than this record gets one now, dated by the last sign-in."""
    sid, auth_time = request.session.get(SID), request.session.get(AUTH_TIME)
    if not sid or not auth_time or not SignIn.objects.filter(sid=sid, user=request.user, ended__isnull=True).exists():
        last = request.user.last_login or timezone.now()
        sid = SignIn.objects.create(user=request.user, created=last).sid
        auth_time = last.timestamp()
        request.session[SID], request.session[AUTH_TIME] = sid, auth_time
    return sid, datetime.fromtimestamp(auth_time, utc.utc)


class SignInMiddleware:
    """A session that came from a sign-in at the account ends when that
    sign-in does: on every other host because it followed it, and on the
    account's own because somebody ended it from elsewhere ("sign out
    everywhere", accounts/staff.py). There, another account that waits in the
    same browser takes its place - for the next page: what was sent from a
    page of the one whose sign-in ended is not done as the other."""

    def __init__(self, get_response):
        self.get_response = get_response

    def __call__(self, request):
        if request.user.is_authenticated:
            sid = request.session.get(SID)
            if sid:
                record = SignIn.objects.filter(sid=sid).first()
                if not hosts.on_account_host(request):
                    if record is None or record.over:
                        logout(request)
                elif record is not None and record.over:
                    waiting = others(request)
                    if not (waiting and switch(request, waiting[0]["user"], over=True)):
                        logout(request)
                    elif request.method not in ("GET", "HEAD", "OPTIONS"):
                        return redirect("account:profile")
        return self.get_response(request)
