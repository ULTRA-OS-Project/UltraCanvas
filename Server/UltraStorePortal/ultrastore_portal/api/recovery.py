"""The recovery keys of the account as a JSON service, at the issuer
(<account root>/v1/..., identity/recovery.py): what UltraAuthenticator and
the UltraAccount application ask (Apps/UltraAccount/core/UltraAccountClient.cpp).

A signed-in application - `Authorization: Bearer <access token>` of a
sign-in that was granted the scope `recovery_keys`:

    GET    /v1/me/recovery-keys          the keys on the account (never a secret) and where a code can go
    POST   /v1/me/recovery-keys          {app, label, secret} -> {recovery_key, channels}; the secret is 32 bytes, hex
    DELETE /v1/me/recovery-keys/<id>     removed: no code releases it again

Anyone holding a key's id - it is in the application's own file:

    GET  /v1/recovery-keys/<id>          {id, app, label, channels: [{channel: email, to}]}, the address masked
    POST /v1/recovery-keys/<id>/code     {channel} -> {sent, channel, to}: a code mailed to the owner
    POST /v1/recovery-keys/<id>/release  {code} -> {secret, app}: the account's half, for that code

Errors are {"error", "error_description"} with a 4xx status, as everywhere
in the portal's JSON service.

Version: 0.1.0
"""

from __future__ import annotations

import json

from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_http_methods, require_POST, require_safe

from ..identity import hosts, provider, recovery
from ..accounts import shield
from ..web.utils import client_address
from .views import answer, error

SCOPE = "recovery_keys"


def _answer(data, status: int = 200):
    response = answer(data, status)
    response["Cache-Control"] = "no-store"
    return response


def _refused(status: int, code: str, description: str):
    response = error(status, code, description)
    response["Cache-Control"] = "no-store"
    if status == 401:
        response["WWW-Authenticate"] = f'Bearer error="{code}"'
    return response


def guarded(view):
    """A RecoveryError as the JSON error it names."""
    def wrapper(request, *args, **kwargs):
        try:
            return view(request, *args, **kwargs)
        except recovery.RecoveryError as refused:
            return _refused(refused.status, refused.code, refused.description)
    wrapper.__name__ = view.__name__
    wrapper.__doc__ = view.__doc__
    return wrapper


def _person(request):
    """Who the bearer token speaks for, with the scope that manages recovery
    keys; a RecoveryError otherwise."""
    header = request.headers.get("Authorization", "")
    token = header[7:].strip() if header.lower().startswith("bearer ") else ""
    if provider.person_of(token) is None:
        raise recovery.RecoveryError(401, "invalid_token", "The access token is wrong, ran out, or was taken back")
    user = provider.person_with_scope(token, SCOPE)
    if user is None:
        raise recovery.RecoveryError(403, "insufficient_scope", "This sign-in was not granted the recovery keys (scope recovery_keys)")
    return user


def _body(request) -> dict:
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        body = None
    if not isinstance(body, dict):
        raise recovery.RecoveryError(400, "bad_request", "The body is a JSON object")
    return body


@hosts.issuer_only
@csrf_exempt
@never_cache
@require_http_methods(["GET", "POST"])
@guarded
def mine(request):
    user = _person(request)
    if request.method == "POST":
        body = _body(request)
        key = recovery.add(user, body.get("app"), body.get("label"), body.get("secret"))
        return _answer({"recovery_key": recovery.public(key), "channels": recovery.channels(user)}, 201)
    return _answer({"recovery_keys": [recovery.public(key) for key in recovery.keys_of(user)], "channels": recovery.channels(user)})


@hosts.issuer_only
@csrf_exempt
@never_cache
@require_http_methods(["DELETE"])
@guarded
def mine_one(request, key_id: str):
    if not recovery.remove(_person(request), key_id):
        raise recovery.RecoveryError(404, "no_such_key", "No such recovery key on this account")
    return _answer({"deleted": True})


def _slowed(request, what: str, limit: int) -> None:
    """Asked without a sign-in, so by where it is asked from - the network,
    as a sign-in's tries are (accounts/shield.py): enough for a person who
    lost a password, too little to try ids or codes by the thousand."""
    if shield.tries("recovery-" + what, "", client_address(request), limit, 3600):
        raise recovery.RecoveryError(429, "too_many_requests", "Too many requests from this address: try again in an hour")


@hosts.issuer_only
@never_cache
@require_safe
@guarded
def info(request, key_id: str):
    _slowed(request, "info", 120)
    key = recovery.find(key_id)
    return _answer({"id": key.key_id, "app": key.app, "label": key.label, "channels": recovery.channels(key.user)})


@hosts.issuer_only
@csrf_exempt
@never_cache
@require_POST
@guarded
def code(request, key_id: str):
    _slowed(request, "code", 30)
    key = recovery.find(key_id)
    return _answer(recovery.send_code(key, str(_body(request).get("channel") or "email")))


@hosts.issuer_only
@csrf_exempt
@never_cache
@require_POST
@guarded
def release(request, key_id: str):
    _slowed(request, "release", 60)
    key = recovery.find(key_id)
    secret = recovery.release(key, str(_body(request).get("code") or ""))
    return _answer({"secret": secret.hex(), "app": key.app})
