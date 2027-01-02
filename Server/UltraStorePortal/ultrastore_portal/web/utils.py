"""Small things the pages share.

Version: 0.3.0 - too_many counts in the database (accounts/shield.py), not in one worker's memory
Version: 0.2.0 - the operator's pages hold to the role (operator_required(to=...), may, refuse_role)
Version: 0.1.0
"""

from __future__ import annotations

from functools import wraps

from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.core.exceptions import PermissionDenied
from django.shortcuts import redirect
from django.urls import reverse
from django.utils.http import url_has_allowed_host_and_scheme

from ..accounts import shield
from ..accounts.roles import allowed
from ..store import services
from ..store.models import PublisherMember


def client_address(request) -> str:
    """Who is asking: the address the web server in front of the portal saw
    (it appends it to X-Forwarded-For), else the connection's."""
    remote = request.META.get("REMOTE_ADDR", "")
    forwarded = request.META.get("HTTP_X_FORWARDED_FOR", "")
    if forwarded and remote in ("127.0.0.1", "::1", ""):
        return forwarded.split(",")[-1].strip()
    return remote


def too_many(request, what: str, limit: int, seconds: int, key: str = "") -> bool:
    """Whether this address did `what` (at `key`: an account, a profile)
    `limit` times in the window already; if not, this time is counted. In the
    database (accounts/shield.py), so the limit is the same whichever of the
    portal's worker processes answers - it was a counter in each one's memory,
    and so as many times the limit as there were workers. An IPv6 address is
    counted as its /64 (shield.place_of). What is a guess at something is
    counted by the network instead: shield.tries."""
    return shield.over(what, shield.digest(f"{what} {shield.place_of(client_address(request))} {key}"), limit, seconds)


def publisher_required(view=None, *, approved: bool = True, roles: tuple | None = PublisherMember.APPS):
    """The console's pages: a signed-in person with a publisher, approved
    unless the page says otherwise; request.publisher is theirs and
    request.publisher_role what they are there. The apps, their listings
    and releases are an owner's and a developer's; a page for other roles
    names them (`roles`; None: every member)."""
    def decorate(inner):
        @wraps(inner)
        @login_required
        def wrapper(request, *args, **kwargs):
            membership = services.membership_of(request.user)
            if membership is None:
                return redirect("console:apply")
            publisher = membership.publisher
            if approved and not publisher.approved:
                return redirect("console:home")
            if roles is not None and membership.role not in roles:
                raise PermissionDenied
            request.publisher, request.publisher_role = publisher, membership.role
            return inner(request, *args, **kwargs)
        return wrapper
    return decorate(view) if view else decorate


def operator_required(view=None, *, to: str = ""):
    """The operator's pages: staff only, and every operator reads them all.
    A page that changes something names what (`to`, a permission of
    accounts/roles.py): anything but reading it is refused to a role
    without - an auditor's, most of all - with a line saying so."""
    def decorate(inner):
        @wraps(inner)
        @login_required
        def wrapper(request, *args, **kwargs):
            if not request.user.is_staff:
                raise PermissionDenied
            if to and request.method not in ("GET", "HEAD", "OPTIONS") and not may(request, to):
                return refuse_role(request)
            return inner(request, *args, **kwargs)
        return wrapper
    return decorate(view) if view else decorate


def may(request, permission: str) -> bool:
    return allowed(request.user.role, permission)


def refuse_role(request):
    """What an operator is told whose role does not carry what they tried,
    back on the page they tried it from."""
    messages.error(request, f"Your role, {request.user.role}, reads this and does not change it.")
    back = request.META.get("HTTP_REFERER", "")
    if not url_has_allowed_host_and_scheme(back, allowed_hosts={request.get_host()}, require_https=request.is_secure()):
        back = reverse("operator:home")
    return redirect(back)
