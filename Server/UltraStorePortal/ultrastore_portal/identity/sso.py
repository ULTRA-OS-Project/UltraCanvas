"""The store signs a person in through the account, and so does UltraVerify.

With two hosts the store's host has no password page: its *Sign in* sends
the person to the account, which sends them back with a code, exactly as
it would for any other service. The store is the account's first client
("ultrastore", one of ours: no consent page), and because both run in this
one process the code is exchanged by a call instead of a request - with the
same checks, the code verifier included.

    /account/signin/?next=    on the store's host: to the account, and back
    /sso/callback             the code for the store's own session
    /account/signout/         the store's session ended, then the account's

With one host none of this is used: the account's session is the store's.

UltraVerify's host (hosts.verify_split) does the same as a client of its own,
"ultraverify", so that its session is no other host's.

Version: 0.5.0 - UltraVerify's host
Version: 0.4.0
"""

from __future__ import annotations

import base64
import hashlib
import secrets
from dataclasses import dataclass
from urllib.parse import urlencode

from django.conf import settings
from django.contrib import messages
from django.contrib.auth import login, logout
from django.http import Http404, HttpResponseRedirect
from django.shortcuts import redirect, resolve_url
from django.urls import reverse
from django.utils.http import url_has_allowed_host_and_scheme
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_POST

from . import hosts, provider, sessions
from .models import Client

CLIENT_ID = "ultrastore"
VERIFY_CLIENT_ID = "ultraverify"
BACKEND = "django.contrib.auth.backends.ModelBackend"
PENDING, ID_TOKEN = "sso_pending", "sso_id_token"


@dataclass(frozen=True)
class Site:
    """A host of ours that signs people in through the account."""

    client_id: str
    name: str
    root: str
    urlconf: str
    home: str        # where a sign-in that failed ends
    signed_in: str   # and one that was asked for by nothing else

    @property
    def callback_uri(self) -> str:
        return self.root + reverse("sso_callback", urlconf=self.urlconf)


def site(request=None) -> Site:
    """The one this request came to."""
    if request is not None and hosts.on_verify_host(request):
        return Site(VERIFY_CLIENT_ID, "UltraVerify", hosts.verify_root(), hosts.VERIFY_URLCONF, "verify:home", "verify:home")
    return Site(CLIENT_ID, "UltraStore", hosts.store_root(), settings.ROOT_URLCONF, "store:home", settings.LOGIN_REDIRECT_URL)


def client(here: Site | None = None) -> Client:
    """The store - or UltraVerify - as the account's client, registered by
    itself and kept in step with where it is."""
    here = here or site()
    wanted = {"redirect_uris": here.callback_uri, "post_logout_redirect_uris": here.root + "/"}
    row, _ = Client.objects.get_or_create(client_id=here.client_id, defaults={
        "name": here.name, "kind": Client.PUBLIC, "trusted": True, "scopes": "openid profile email", **wanted})
    if any(getattr(row, name) != value for name, value in wanted.items()):
        for name, value in wanted.items():
            setattr(row, name, value)
        row.save(update_fields=list(wanted))
    return row


def _next(request, target: str) -> str:
    # A path on this host and nothing else: "foo" would be taken for the
    # name of a page later on, and "//host" for another host.
    if (target.startswith("/") and not target.startswith("//")
            and url_has_allowed_host_and_scheme(target, allowed_hosts={request.get_host()}, require_https=request.is_secure())):
        return target
    return resolve_url(site(request).signed_in)


@never_cache
def start(request, target: str = "", choose: bool = False):
    """Sign in on the store's host: off to the account - with `choose` also
    for somebody who is signed in, to go on as another of their accounts."""
    target = _next(request, target or request.GET.get("next", ""))
    if request.user.is_authenticated and not choose:
        return redirect(target)
    state, verifier, nonce = secrets.token_urlsafe(24), secrets.token_urlsafe(48), secrets.token_urlsafe(24)
    request.session[PENDING] = {"state": state, "verifier": verifier, "nonce": nonce, "next": target}
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).decode().rstrip("=")
    here = site(request)
    query = {"response_type": "code", "client_id": client(here).client_id, "redirect_uri": here.callback_uri, "scope": "openid profile email",
             "state": state, "nonce": nonce, "code_challenge": challenge, "code_challenge_method": "S256"}
    if choose:
        query["prompt"] = "select_account"
    return HttpResponseRedirect(hosts.account_url("oidc:authorize") + "?" + urlencode(query))


@never_cache
def callback(request):
    """Back from the account with the code."""
    if hosts.on_account_host(request):
        raise Http404
    here = site(request)
    pending = request.session.pop(PENDING, None)
    state = request.GET.get("state", "")
    if not pending or not state or not secrets.compare_digest(state.encode(), pending["state"].encode()):
        messages.error(request, "That sign-in was not started here, or it was started twice. Try again.")
        return redirect(here.home)
    if request.GET.get("iss") != provider.issuer() or request.GET.get("error"):
        messages.error(request, "The account did not sign you in. Try again.")
        return redirect(here.home)
    try:
        grant = provider.redeem_code(client(here), request.GET.get("code", ""), here.callback_uri, pending["verifier"])
    except provider.OAuthError:
        messages.error(request, "The sign-in ran out before it was finished. Try again.")
        return redirect(here.home)
    if grant.nonce != pending["nonce"]:
        grant.revoke()
        messages.error(request, "The account answered another request than the one sent. Try again.")
        return redirect(here.home)
    login(request, grant.user, backend=BACKEND)
    request.session[sessions.SID] = grant.sid
    request.session[ID_TOKEN] = provider.id_token(grant)
    return redirect(pending["next"])


@never_cache
@require_POST
def signout(request):
    """Sign out on the store's host: here first, then at the account, which
    is told which sign-in is meant by the token it issued for it."""
    hint = request.session.get(ID_TOKEN, "")
    logout(request)
    here = site(request)
    query = {"client_id": here.client_id, "post_logout_redirect_uri": here.root + "/"}
    if hint:
        query["id_token_hint"] = hint
    return HttpResponseRedirect(hosts.account_url("oidc:logout") + "?" + urlencode(query))
