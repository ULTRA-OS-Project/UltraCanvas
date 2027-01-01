# Server/ChatCubeRelay/chatcube_relay/plans.py
# Whether a ChatCube ID has a paid plan: the pass its owner's account gives
# Version: 1.19.0
# Last Modified: 2026-12-29
# Author: UltraCanvas Framework
"""Whether a ChatCube ID has a paid plan.

An SMS costs whoever runs the relay money, and a relay that texts a code to
any number for any ID is paid for by its operator to whoever asks often
enough ("SMS pumping"). So a phone number is confirmed only for an ID whose
owner pays for a plan - and the relay knows no accounts and no payments.
The store's portal does: it signs a **pass** for one ChatCube ID
(`POST /v1/chatcube/plan-pass` there, with the account's own sign-in), the
owner's ChatCube hands it to the relay (`PUT /v1/profile/plan`), and this
module reads it.

A pass is a JWT signed RS256 with the key the portal signs its identity
tokens with (`GET <issuer>/oauth/jwks`). Its claims:

    iss           the portal's account address, as CHATCUBE_RELAY_PLAN_ISSUER names it
    aud           "chatcube-relay"
    purpose       "chatcube_plan" - an identity token of the same key is no pass
    sub           the account, as a name of its own for the relay (never its number)
    chatcube_id   the ID the account vouches for
    paid_until    the day the paid period ends, "2027-01-31"
    iat, exp      a pass is good for minutes: it is made when it is needed

What comes of it - one account vouches for one ID at a time, and so many
codes a month - is app.py's (PUT /v1/profile/plan, send_phone_code).
"""

from __future__ import annotations

import base64
import datetime
import http.client
import json
import logging
import threading
import time
import urllib.request
from dataclasses import dataclass

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import padding
from cryptography.hazmat.primitives.asymmetric.rsa import RSAPublicNumbers

from .config import Settings

log = logging.getLogger("chatcube_relay.plans")

AUDIENCE = "chatcube-relay"
PURPOSE = "chatcube_plan"
KEYS_TIMEOUT_SECONDS = 10
KEYS_KEPT_SECONDS = 3600            # the portal's keys change when it rotates them: seldom
KEYS_ASKED_AGAIN_SECONDS = 60       # for a key that is not among them: a new one, or nobody's
CLOCK_LEEWAY_SECONDS = 120
MAX_PASS_SECONDS = 3600             # a pass that claims to be good for longer is not one of the portal's
MIN_KEY_BITS = 2048


class NotAPass(Exception):
    """Why a pass is not taken; the text is for the person who sent it."""


@dataclass(frozen=True)
class Plan:
    account: str        # who pays, as the portal names them for the relay
    user_id: str        # the ChatCube ID the account vouches for
    paid_until: int     # the end of the last paid day, seconds since 1970 (UTC)


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def _key_of(jwk: dict):
    """The RSA public key of one entry of a key set; None for any other."""
    if not isinstance(jwk, dict) or jwk.get("kty") != "RSA" or jwk.get("use", "sig") != "sig":
        return None
    try:
        key = RSAPublicNumbers(int.from_bytes(_unb64(jwk["e"]), "big"),
                               int.from_bytes(_unb64(jwk["n"]), "big")).public_key()
    except (KeyError, TypeError, ValueError):
        return None
    return key if key.key_size >= MIN_KEY_BITS else None


def keys_of(key_set: str | dict) -> dict[str, object]:
    """The keys of a JWKS document by their id."""
    try:
        document = json.loads(key_set) if isinstance(key_set, str) else key_set
        entries = document["keys"]
    except (ValueError, TypeError, KeyError):
        return {}
    keys = {}
    for entry in entries if isinstance(entries, list) else []:
        key = _key_of(entry)
        if key is not None and isinstance(entry.get("kid"), str):
            keys[entry["kid"]] = key
    return keys


def end_of_day(day: str) -> int | None:
    """"2027-01-31" -> the last second of that day, UTC. None for no date."""
    try:
        date = datetime.date.fromisoformat(day)
    except (TypeError, ValueError):
        return None
    return int(datetime.datetime(date.year, date.month, date.day, 23, 59, 59,
                                 tzinfo=datetime.timezone.utc).timestamp())


class PlanChecker:
    """Reads the passes of one portal. Blocking where it fetches the portal's
    keys: the app calls `read` on a worker thread."""

    def __init__(self, settings: Settings) -> None:
        self.issuer = (settings.plan_issuer or "").rstrip("/")
        self._keys_url = settings.plan_keys_url or (self.issuer + "/oauth/jwks" if self.issuer else "")
        self._fixed = keys_of(settings.plan_keys) if settings.plan_keys else {}
        self._keys: dict[str, object] = dict(self._fixed)
        self._fetched_at = 0.0
        self._lock = threading.Lock()
        if settings.plan_keys and not self._fixed:
            log.warning("CHATCUBE_RELAY_PLAN_KEYS holds no RSA key of %d bits or more: no pass will be taken",
                        MIN_KEY_BITS)
        if self.issuer and not self._fixed and not self._keys_url.lower().startswith("https://"):
            log.warning("the portal's keys are fetched from %s, which is not https: whoever sits between "
                        "can sign a pass", self._keys_url)

    @property
    def configured(self) -> bool:
        """Whether this relay can tell a paid plan at all."""
        return bool(self.issuer and (self._fixed or self._keys_url))

    def _key(self, kid: str):
        with self._lock:
            key = self._keys.get(kid)
            age = time.time() - self._fetched_at
            if self._fixed or (key is not None and age < KEYS_KEPT_SECONDS) or \
                    (key is None and age < KEYS_ASKED_AGAIN_SECONDS):
                return key
            self._fetched_at = time.time()
            try:
                with urllib.request.urlopen(self._keys_url, timeout=KEYS_TIMEOUT_SECONDS) as response:
                    fetched = keys_of(response.read(256 * 1024).decode("utf-8", "replace"))
            except (OSError, ValueError, http.client.HTTPException) as error:
                log.warning("the portal's keys could not be fetched from %s: %s", self._keys_url, error)
                return key      # the one from before, if any: a portal that is away takes no plan back
            if fetched:
                self._keys = fetched
            return self._keys.get(kid)

    def read(self, text: str, now: float | None = None) -> Plan:
        """The plan a pass states, or NotAPass."""
        if not self.configured:
            raise NotAPass("This relay does not check plans")
        now = time.time() if now is None else now
        try:
            header_b64, claims_b64, signature_b64 = text.split(".")
            header = json.loads(_unb64(header_b64))
            signature = _unb64(signature_b64)
            if not isinstance(header, dict) or header.get("alg") != "RS256" or not isinstance(header.get("kid"), str):
                raise ValueError("not RS256, or no key named")
            claims = json.loads(_unb64(claims_b64))
            if not isinstance(claims, dict):
                raise ValueError("no claims")
        except (ValueError, TypeError, RecursionError) as error:
            raise NotAPass("That is not a pass") from error
        key = self._key(header["kid"])
        if key is None:
            raise NotAPass("The pass is not signed with a key of this relay's account service")
        try:
            key.verify(signature, (header_b64 + "." + claims_b64).encode(), padding.PKCS1v15(), hashes.SHA256())
        except InvalidSignature as error:
            raise NotAPass("The pass's signature is wrong") from error
        audience = claims.get("aud")
        if claims.get("iss") != self.issuer or claims.get("purpose") != PURPOSE or \
                AUDIENCE not in (audience if isinstance(audience, list) else [audience]):
            raise NotAPass("The pass was not made for this relay")
        issued, expires = claims.get("iat"), claims.get("exp")
        if type(issued) is not int or type(expires) is not int or expires - issued > MAX_PASS_SECONDS:
            raise NotAPass("The pass does not say for how long it is good")
        if issued - CLOCK_LEEWAY_SECONDS > now or expires + CLOCK_LEEWAY_SECONDS < now:
            raise NotAPass("The pass has run out - ask for a new one")
        account, user_id = claims.get("sub"), claims.get("chatcube_id")
        paid_until = end_of_day(claims.get("paid_until"))
        if not isinstance(account, str) or not 8 <= len(account) <= 128 or not isinstance(user_id, str) or \
                not user_id or paid_until is None:
            raise NotAPass("The pass does not say whose plan it is")
        return Plan(account, user_id, paid_until)
