"""The OpenID Connect endpoints, at the issuer (the account's host).

    GET       /.well-known/openid-configuration   what the account can do, and where
    GET       /oauth/jwks                         the keys the identity tokens verify with
    GET, POST /oauth/authorize                    a service asks to sign a person in
    POST      /oauth/authorize/decide             the person's answer on the consent page
    POST      /oauth/token                        the code, or a refresh token, for tokens
    GET, POST /oauth/userinfo                     the person, for an access token
    POST      /oauth/introspect                   is this token good? (a resource server asks)
    POST      /oauth/revoke                       a token given back
    GET, POST /oauth/logout                       a service signs the person out at the account
    POST      /oauth/logout/confirm               ... after the person said so

What a service's server or an application calls (token, userinfo,
introspect, revoke, the two documents) carries no cookie and may be asked
from any origin. What a person's browser opens (authorize, logout) uses the
account's session, and whatever changes something there - the consent, the
sign-out - is a form of the account's own, with its CSRF token.

Which account. A browser may be signed in to several (sessions.py). A
request that says prompt=select_account - or any request, once more than
one account is signed in here - goes by the chooser first (web/account.py,
`choose`): go on as one of them, add another, or create one. prompt=create
(OpenID Connect's *Initiating User Registration*) starts at the sign-up page
instead, and the person comes back here once the new address is confirmed.

What UltraVerify confirmed - that somebody is 18, their checked name - is
told to no service, ours included, before the person ticked it on the consent
page. A service hears nothing of a box that was left empty, and the answer
is then the same as for somebody of whom there is nothing to tell
(verify/told.py).
"""

from __future__ import annotations

import secrets
import time
from urllib.parse import parse_qsl, urlencode, urlsplit, urlunsplit

from django.contrib.auth import logout as end_session
from django.core import signing
from django.http import HttpResponse, HttpResponseRedirect, JsonResponse
from django.shortcuts import render
from django.urls import reverse
from django.utils import timezone
from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_http_methods, require_POST, require_safe

from ..accounts import shield
from ..verify import told
from ..web.utils import client_address
from . import hosts, keys, provider, sessions
from .models import SCOPES, VERIFIED, Client, Consent, is_loopback

PENDING = "oidc_pending"
FAILURES, FAILURE_WINDOW = 30, 300
JUST_SIGNED_IN = 30
# The note on a request that the account asked the person something on its
# behalf - the password again, which account, a new account - and how long
# the way back from that page is good.
DEMAND, DEMAND_SALT, DEMAND_AGE = "login_asked", "ultrastore-portal.oidc.login-asked", 3600
PROMPT_VALUES = ["none", "login", "consent", "select_account", "create"]


class Redirect(HttpResponseRedirect):
    # A service's address: https, or http on the person's own machine.
    allowed_schemes = ["https", "http"]


# -- answers ------------------------------------------------------------------

def _json(data: dict, status: int = 200) -> JsonResponse:
    response = JsonResponse(data, status=status)
    response["Cache-Control"] = "no-store"
    response["Pragma"] = "no-cache"
    response["Access-Control-Allow-Origin"] = "*"
    return response


def _preflight() -> HttpResponse:
    response = HttpResponse(status=204)
    response["Access-Control-Allow-Origin"] = "*"
    response["Access-Control-Allow-Methods"] = "GET, POST, OPTIONS"
    response["Access-Control-Allow-Headers"] = "Authorization, Content-Type"
    response["Access-Control-Max-Age"] = "600"
    return response


def _error(error: provider.OAuthError, bearer: bool = False) -> JsonResponse:
    response = _json({"error": error.error, "error_description": error.description}, error.status)
    if error.status == 401:
        response["WWW-Authenticate"] = f'Bearer error="{error.error}"' if bearer else 'Basic realm="account"'
    return response


def _with_query(uri: str, **params) -> str:
    parts = urlsplit(uri)
    query = parse_qsl(parts.query, keep_blank_values=True) + [(key, value) for key, value in params.items() if value != ""]
    return urlunsplit((parts.scheme, parts.netloc, parts.path, urlencode(query), ""))


def _back(redirect_uri: str, **params) -> HttpResponse:
    """The person sent back to the service, with the code or with what went
    wrong, and with who is answering (RFC 9207)."""
    response = Redirect(_with_query(redirect_uri, **params, iss=provider.issuer()))
    response["Cache-Control"] = "no-store"
    return response


def _problem(request, message: str, status: int = 400) -> HttpResponse:
    return render(request, "identity/error.html", {"message": message}, status=status)


def _failures_of(request, client_id: str) -> str:
    # By the address itself, not its network or its /64: at thirty wrong
    # secrets the right one is refused too, and a service's server shares its
    # network with a hosting company's other customers, who must not be able
    # to shut its sign-in.
    return shield.digest(f"oidc-fail {client_address(request)} {client_id}")


def _too_many_failures(request, client_id: str) -> bool:
    # In the database, the same for every worker process (accounts/shield.py).
    return shield.count("oidc-fail", _failures_of(request, client_id), FAILURE_WINDOW) >= FAILURES


def _count_failure(request, client_id: str) -> None:
    shield.note("oidc-fail", _failures_of(request, client_id))


# -- the two documents --------------------------------------------------------

def _endpoint(name: str) -> str:
    return hosts.account_url("oidc:" + name)


@hosts.issuer_only
@require_safe
def discovery(request):
    methods = ["client_secret_basic", "client_secret_post", "none"]
    response = _json({
        "issuer": provider.issuer(),
        "authorization_endpoint": _endpoint("authorize"),
        "token_endpoint": _endpoint("token"),
        "userinfo_endpoint": _endpoint("userinfo"),
        "jwks_uri": _endpoint("jwks"),
        "introspection_endpoint": _endpoint("introspect"),
        "revocation_endpoint": _endpoint("revoke"),
        "end_session_endpoint": _endpoint("logout"),
        "response_types_supported": ["code"],
        "response_modes_supported": ["query"],
        "grant_types_supported": ["authorization_code", "refresh_token"],
        "code_challenge_methods_supported": ["S256"],
        "subject_types_supported": ["public", "pairwise"],
        "id_token_signing_alg_values_supported": [keys.ALGORITHM],
        "scopes_supported": [scope for scope in SCOPES if scope in told.available(SCOPES)],
        "claims_supported": ["sub", "iss", "aud", "exp", "iat", "auth_time", "nonce", "sid", "at_hash", "name", "email", "email_verified"],
        **told.discovery(),
        "token_endpoint_auth_methods_supported": methods,
        "introspection_endpoint_auth_methods_supported": methods[:2],
        "revocation_endpoint_auth_methods_supported": methods,
        "claims_parameter_supported": False,
        "request_parameter_supported": False,
        "request_uri_parameter_supported": False,
        "authorization_response_iss_parameter_supported": True,
        "prompt_values_supported": PROMPT_VALUES,
        # Not OpenID Connect's: where an application that has no pages of
        # its own sends a person - to register, and to their account - and
        # where the account's own JSON service is (api/recovery.py).
        "ultraos_signup_page": hosts.account_url("signup"),
        "ultraos_account_page": hosts.account_url("profile"),
        "ultraos_account_api": provider.issuer() + "/v1",
    })
    response["Cache-Control"] = "public, max-age=3600"
    del response["Pragma"]
    return response


@hosts.issuer_only
@require_safe
def jwks(request):
    response = _json(keys.jwks())
    response["Cache-Control"] = "public, max-age=3600"
    del response["Pragma"]
    return response


# -- a service asks to sign a person in ----------------------------------------

def _onward(params: dict, note: bool = True) -> str:
    """The way back to this request from a page of the account's. With a
    note the account signed - when it sent the person away - the request
    goes on only for what the person did after that: without it, opening
    the way back by hand would pass for having signed in, or having chosen."""
    params = {key: value for key, value in params.items() if key != DEMAND}
    if note:
        params[DEMAND] = signing.dumps(time.time(), salt=DEMAND_SALT)
    return reverse("oidc:authorize") + "?" + urlencode(params)


def _sign_in_first(request, params: dict, auth_request: provider.AuthRequest, again: bool, asked: bool) -> HttpResponse:
    """To the sign-in page, and from there back to this request. When the
    password is asked for again (prompt=login), the way back carries the
    note, and the request goes on only for a sign-in that is newer."""
    query = {"next": _onward(params, note=asked)}
    if again:
        query["reauth"] = "1"
    if auth_request.login_hint:
        query["login_hint"] = auth_request.login_hint
    return HttpResponseRedirect(reverse("account:signin") + "?" + urlencode(query))


def _choose_first(params: dict) -> HttpResponse:
    """To the chooser: which of the accounts signed in here, another one,
    or a new one."""
    return HttpResponseRedirect(reverse("account:choose") + "?" + urlencode({"next": _onward(params)}))


def _sign_up_first(params: dict) -> HttpResponse:
    return HttpResponseRedirect(reverse("account:signup") + "?" + urlencode({"next": _onward(params)}))


def _answered_since_asked(request, params: dict, password: bool) -> bool:
    """Whether the person answered after the account asked on this
    request's behalf: gave the password (also as a new account's first
    sign-in), or - where the password is not what was asked for - picked
    an account on the chooser."""
    try:
        asked = signing.loads(params.get(DEMAND, ""), salt=DEMAND_SALT, max_age=DEMAND_AGE)
    except signing.BadSignature:
        return False
    if not isinstance(asked, (int, float)):
        return False
    if request.session.get(sessions.AUTH_TIME, 0) > asked:
        return True
    return not password and request.session.get(sessions.CHOSEN, 0) > asked


def _grant(request, auth_request: provider.AuthRequest) -> HttpResponse:
    sid, auth_time = sessions.current(request)
    code = provider.authorize(auth_request, request.user, sid, auth_time)
    return _back(auth_request.redirect_uri, code=code, state=auth_request.state)


@hosts.issuer_only
@csrf_exempt   # a request, not a change: the person's answer is `decide`, which is not exempt
@never_cache
@require_http_methods(["GET", "POST"])
def authorize(request):
    sent = request.POST if request.method == "POST" else request.GET
    if any(len(values) > 1 for _, values in sent.lists()):
        # Two return addresses, say: which one was checked and which one is
        # used must never be a question (RFC 6749, 3.1).
        return _problem(request, "This request names something twice. A service sends each thing once.")
    params = sent.dict()
    try:
        auth_request = provider.read_request(params)
    except provider.Refused as refused:
        return _problem(request, str(refused))
    except provider.RedirectError as error:
        return _back(error.redirect_uri, error=error.error, error_description=error.description, state=error.state)
    client, prompt = auth_request.client, auth_request.prompt

    signed_in = request.user.is_authenticated
    stale = False
    if signed_in and auth_request.max_age is not None:
        # Someone who signed in a moment ago has just done what max_age asks
        # for, max_age=0 included: sending them to the password again would
        # never end. The token's auth_time says when it was, either way.
        _, auth_time = sessions.current(request)
        stale = (timezone.now() - auth_time).total_seconds() > max(auth_request.max_age, JUST_SIGNED_IN)
    if "none" in prompt:
        if not signed_in or stale:
            return _back(auth_request.redirect_uri, error="login_required", state=auth_request.state)
    else:
        # Which account, and whether the password is wanted again. More
        # than one account signed in here is a question in itself; a service
        # asks it with prompt=select_account, and for a new account with
        # prompt=create.
        listed = sessions.accounts(request)
        choice = bool(prompt & {"select_account", "create"}) or len(listed) > 1
        password = "login" in prompt
        if "create" in prompt and not _answered_since_asked(request, params, password=False):
            return _sign_up_first(params)
        if not signed_in and listed:
            return _choose_first(params)   # the others are still signed in here
        if not signed_in or stale or (password and not _answered_since_asked(request, params, password=True)):
            return _sign_in_first(request, params, auth_request, again=signed_in, asked=password or choice)
        if choice and not _answered_since_asked(request, params, password=False):
            return _choose_first(params)

    # Who is asked: everyone a service that is not ours has not asked
    # before - and always, ours or not, when the answer goes to a port on
    # the person's own machine. Anything running there can claim to be that
    # application, so the person says yes each time (RFC 8252, 8.6).
    # What UltraVerify confirmed is asked for by every service, ours too.
    local = is_loopback(auth_request.redirect_uri)
    plain = [scope for scope in auth_request.scope if scope not in VERIFIED]
    consent = Consent.objects.filter(user=request.user, client=client).first()
    ask = (local or not client.trusted) and (local or "consent" in prompt or consent is None or not consent.covers(set(plain)))
    if ask or not told.settled(request.user, client, consent, auth_request.scope):
        if "none" in prompt:
            return _back(auth_request.redirect_uri, error="consent_required", state=auth_request.state)
        key = secrets.token_urlsafe(16)
        pending = dict(list(request.session.get(PENDING, {}).items())[-4:])   # a few tabs, not a pile
        pending[key] = params
        request.session[PENDING] = pending
        return render(request, "identity/consent.html", {
            "client": client, "key": key, "scopes": [(scope, SCOPES[scope]) for scope in plain if scope != "openid"] if ask else [],
            "confirmed": told.questions(request.user, client, consent, auth_request.scope), "get_url": told.get_url(client, auth_request.scope, hosts.account_root() + _onward(params, note=False)),
            "host": urlsplit(auth_request.redirect_uri).hostname,
            "choose_url": reverse("account:choose") + "?" + urlencode({"next": _onward(params)})})
    return _grant(request, auth_request)


@hosts.issuer_only
@never_cache
@require_POST
def decide(request):
    pending = dict(request.session.get(PENDING, {}))
    params = pending.pop(request.POST.get("request", ""), None)
    request.session[PENDING] = pending
    if params is None:
        return _problem(request, "This request is no longer open. Go back to the service and start again.")
    try:
        auth_request = provider.read_request(params)
    except provider.Refused as refused:
        return _problem(request, str(refused))
    except provider.RedirectError as error:
        return _back(error.redirect_uri, error=error.error, error_description=error.description, state=error.state)
    if not request.user.is_authenticated:
        return HttpResponseRedirect(reverse("oidc:authorize") + "?" + urlencode(params))
    if request.POST.get("decision") != "allow":
        return _back(auth_request.redirect_uri, error="access_denied", state=auth_request.state)
    client = auth_request.client
    # A box left empty, and one for what cannot be said, leave the request the same way.
    yes = set(told.sayable(request.user, client, set(request.POST.getlist("tell")) & set(auth_request.scope)))
    no = set(told.asked(auth_request.scope)) - yes
    auth_request.scope = [scope for scope in auth_request.scope if scope not in no]
    consent, _ = Consent.objects.get_or_create(user=request.user, client=client, defaults={"scope": ""})
    consent.scope = " ".join(sorted((set(consent.scope.split()) | set(auth_request.scope)) - no))
    consent.granted = timezone.now()
    consent.save()
    told.declined(request.user, client, no)
    return _grant(request, auth_request)


# -- what a service's server asks ----------------------------------------------

def _client(request) -> Client:
    """The client, proven. What is counted and slowed down is guessing at a
    client's secret, by the client that is named - never a code or a token
    that was refused: those are 256 random bits nobody guesses, and counting
    them would let anyone who feeds a service junk codes shut its sign-in."""
    authorization = request.headers.get("Authorization", "")
    client_id = provider.presented_client_id(authorization, request.POST)
    if _too_many_failures(request, client_id):
        raise provider.OAuthError("slow_down", "Too many wrong secrets for this client. Wait a few minutes.", 429)
    try:
        return provider.authenticate_client(authorization, request.POST)
    except provider.OAuthError as error:
        if error.error == "invalid_client":
            _count_failure(request, client_id)
        raise


@hosts.issuer_only
@csrf_exempt
@require_http_methods(["POST", "OPTIONS"])
def token(request):
    if request.method == "OPTIONS":
        return _preflight()
    try:
        client = _client(request)
        grant_type = request.POST.get("grant_type", "")
        if grant_type == "authorization_code":
            grant = provider.redeem_code(client, request.POST.get("code", ""), request.POST.get("redirect_uri", ""), request.POST.get("code_verifier", ""))
            return _json(provider.issue_tokens(grant))
        if grant_type == "refresh_token":
            return _json(provider.refresh(client, request.POST.get("refresh_token", ""), request.POST.get("scope", "")))
        raise provider.OAuthError("unsupported_grant_type", "The grant is authorization_code or refresh_token.")
    except provider.OAuthError as error:
        return _error(error)


@hosts.issuer_only
@csrf_exempt
@require_http_methods(["GET", "POST", "OPTIONS"])
def userinfo(request):
    if request.method == "OPTIONS":
        return _preflight()
    header = request.headers.get("Authorization", "")
    value = header[7:].strip() if header.lower().startswith("bearer ") else request.POST.get("access_token", "")
    try:
        return _json(provider.userinfo(value))
    except provider.OAuthError as error:
        return _error(error, bearer=True)


@hosts.issuer_only
@csrf_exempt
@require_POST
def introspect(request):
    try:
        return _json(provider.introspect(_client(request), request.POST.get("token", "")))
    except provider.OAuthError as error:
        return _error(error)


@hosts.issuer_only
@csrf_exempt
@require_http_methods(["POST", "OPTIONS"])
def revoke(request):
    if request.method == "OPTIONS":
        return _preflight()
    try:
        provider.revoke(_client(request), request.POST.get("token", ""))
    except provider.OAuthError as error:
        return _error(error)
    return _json({})


# -- a service signs the person out at the account -------------------------------

def _signed_out(request, target: str) -> HttpResponse:
    if target:
        return Redirect(target)
    return render(request, "identity/signed_out.html")


@hosts.issuer_only
@csrf_exempt   # asked by a service; without the session's own token it only ever asks the person
@never_cache
@require_http_methods(["GET", "POST"])
def logout(request):
    """A service that signed the person in says they signed out. It proves
    which sign-in it means with the identity token it was given; without
    that proof the person is asked first, so that no page can sign anyone
    out by linking here."""
    sent = request.POST if request.method == "POST" else request.GET
    if any(len(values) > 1 for _, values in sent.lists()):
        return _problem(request, "This request names something twice. A service sends each thing once.")
    params = sent.dict()
    claims = keys.verify(params.get("id_token_hint", ""), include_retired=True) if params.get("id_token_hint") else None
    if claims is not None and claims.get("iss") != provider.issuer():
        claims = None
    client = Client.objects.filter(client_id=(claims or {}).get("aud") or params.get("client_id", ""), active=True).first()
    target = params.get("post_logout_redirect_uri", "")
    if not (client and target and client.allows_redirect(target, post_logout=True)):
        target = ""
    elif params.get("state"):
        target = _with_query(target, state=params["state"])

    sid = (claims or {}).get("sid") or ""
    if sid and sessions.drop(request, sid):
        return _signed_out(request, target)   # one of the accounts waiting beside the one this browser acts as
    if not request.user.is_authenticated:
        return _signed_out(request, target)
    if sid and sid == request.session.get(sessions.SID):
        end_session(request)
        return _signed_out(request, target)
    key = secrets.token_urlsafe(16)
    request.session["oidc_logout"] = {key: target}
    return render(request, "identity/logout.html", {"key": key, "client": client, "others": len(sessions.others(request))})


@hosts.issuer_only
@never_cache
@require_POST
def logout_confirm(request):
    target = request.session.get("oidc_logout", {}).get(request.POST.get("request", ""), "")
    end_session(request)
    return _signed_out(request, target)
