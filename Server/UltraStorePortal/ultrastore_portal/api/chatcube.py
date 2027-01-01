"""A ChatCube ID's paid plan, said to its relay.

A ChatCube relay texts the code that confirms a phone number, and every SMS
is its operator's money - so it texts one only for a ChatCube ID whose owner
pays for a plan (Server/ChatCubeRelay/README.md, *Phone numbers and what an
SMS costs*). The relay knows no accounts; the account says it, in a **pass**
the owner's ChatCube carries there:

    POST /v1/chatcube/plan-pass   {chatcube_id}    Authorization: Bearer <access token> of the account's sign-in
        -> {plan_pass, paid_until, expires_in}
        402 plan_required {url}   the account pays for nothing now; `url` is where it can

The pass is a JWT signed with the key of the identity tokens (RS256, GET
/oauth/jwks), which is how a relay checks it without asking here:

    iss          the account address (the issuer of everything else we sign)
    aud          "chatcube-relay"
    purpose      "chatcube_plan" - so that no identity token is ever taken for a pass
    sub          the account, under a name of its own for the relays: never its number, and not what any other service is told
    chatcube_id  the ChatCube ID the account vouches for
    paid_until   the last day of what is paid for, "2027-01-31"
    iat, exp     ten minutes: a pass is made when it is needed

The account vouches for whichever ID its owner names - the relay takes a pass
only from that ID's own device, lets one account stand for one ID at a time,
and counts the codes by `sub`. Nothing is kept here.

Version: 0.1.0
"""

from __future__ import annotations

import hashlib
import hmac
import json
import re
import time

from django.urls import reverse
from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_POST

from ..identity import hosts, keys, provider
from ..storage import services
from ..web.utils import too_many
from .views import answer, error

AUDIENCE = "chatcube-relay"
PURPOSE = "chatcube_plan"
PASS_SECONDS = 600
PASSES_AN_HOUR = 30                      # of one account from one address: one is asked for when a profile opens
CHATCUBE_ID = re.compile("[0-9a-f]{32}")   # the first half of the SHA-256 of the ID's key, as the relay names it


def account_name(user) -> str:
    """Who pays, as the relays know them: the same every time, and nobody's
    name anywhere else (an identity token's `sub` is made the same way, for
    its own service)."""
    return keys.b64(hmac.new(keys.subject_secret(), f"{AUDIENCE}|{user.pk}".encode(), hashlib.sha256).digest())


def paid_until(user):
    """The last day of what this account pays for, or None: the storage it
    bought and still has (storage/services.py)."""
    days = [p.order.valid_until for p in services.purchases(user) if p.lasts]
    return max(days) if days else None


def make_pass(user, chatcube_id: str, until) -> str:
    now = int(time.time())
    return keys.sign({"iss": provider.issuer(), "aud": AUDIENCE, "purpose": PURPOSE, "sub": account_name(user),
                      "chatcube_id": chatcube_id, "paid_until": until.isoformat(), "iat": now, "exp": now + PASS_SECONDS})


@csrf_exempt
@never_cache
@require_POST
def plan_pass(request):
    header = request.headers.get("Authorization", "")
    user = provider.person_of(header[7:].strip() if header.lower().startswith("bearer ") else "")
    if user is None:
        response = error(401, "invalid_token", "The access token is missing, wrong, ran out, or was taken back")
        response["WWW-Authenticate"] = 'Bearer error="invalid_token"'
        return response
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        body = None
    chatcube_id = body.get("chatcube_id") if isinstance(body, dict) else None
    if not isinstance(chatcube_id, str) or not CHATCUBE_ID.fullmatch(chatcube_id):
        return error(400, "bad_request", "The body is a JSON object with chatcube_id, the ChatCube ID as its relay names it")
    if too_many(request, "chatcube-pass", PASSES_AN_HOUR, 3600, key=str(user.pk)):
        return error(429, "too_many", "Too many passes were asked for. Try again in an hour.")
    until = paid_until(user)
    if until is None:
        return answer({"error": "plan_required", "error_description": "This account pays for no plan. A phone number is confirmed for a ChatCube ID "
                       "whose owner has one.", "url": hosts.store_root() + reverse("storage:home")}, 402)
    return answer({"plan_pass": make_pass(user, chatcube_id, until), "paid_until": until.isoformat(), "expires_in": PASS_SECONDS})
