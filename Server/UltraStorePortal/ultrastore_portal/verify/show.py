"""A code somebody shows: one statement about them, their first name and an
initial, and the time, signed by UltraVerify and good for five minutes
(constants.SHOW_SECONDS).

    <key id>.<payload>.<signature>        each base64url without padding, the key id as it is

The payload is the JSON object {"s": statement, "n": "Dana B.", "l": strength,
"t": seconds since 1970, "o": an organisation's name, for "acts"}; the
signature is Ed25519 over "ultraverify show v1\\n" and the code up to its last
point. Whoever scans it needs the public keys (GET /v1/verify/keys) and nothing
else - no account and no network: Apps/UltraVerify/core/ShownCode.cpp is the
same check in the application. As a QR code it is the address of a page that
makes the check here, for a telephone without the application.

What it cannot do is stop somebody from handing a friend their telephone. The
name on it is there to be asked for.

Version: 0.2.0
"""

from __future__ import annotations

import base64
import hashlib
import json
import time
from dataclasses import dataclass

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

from ..identity import hosts
from ..store.services import audit
from . import constants, people, seal, services
from .models import Proof

CONTEXT = b"ultraverify show v1\n"
AHEAD = 60                      # a clock may be this far off, the other way
MOST = 2000                     # characters of a code

TEXTS = {"age_16": "16 or older", "age_18": "18 or older", "identity": "Their identity was checked", "acts": "May act for"}


@dataclass
class Shown:
    what: str
    name: str
    strength: str
    at: int
    organisation: str = ""

    @property
    def text(self) -> str:
        return f"{TEXTS[self.what]} {self.organisation}".strip()


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def _unb64(text: str) -> bytes:
    data = base64.b64decode(text + "=" * (-len(text) % 4), altchars=b"-_", validate=True)
    if _b64(data) != text:      # the bits left over in the last character: one code has one spelling
        raise ValueError("another spelling of the same bytes")
    return data


def _public() -> bytes:
    return seal.signer().public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)


def _key_id(public: bytes) -> str:
    return hashlib.sha256(public).hexdigest()[:8]


def keys() -> list[dict]:
    """The public keys codes are signed with today."""
    if not seal.configured():
        return []
    public = _public()
    return [{"kid": _key_id(public), "alg": "Ed25519", "key": _b64(public)}]


# --------------------------------------------------------------------- showing

def choices(user) -> list[dict]:
    """What this person can show today: {"what", "organisation", "text"}."""
    if not services.enabled() or _name(user.pk) is None:
        return []
    over = services.age_over(user.pk)
    out = [{"what": what, "organisation": "", "text": TEXTS[what]} for what, years in (("age_18", 18), ("age_16", 16)) if over >= years]
    if services.checked(user.pk) is None:
        return out
    return [*out, {"what": "identity", "organisation": "", "text": TEXTS["identity"]}] + [{"what": "acts", "organisation": row["id"], "text": f"{TEXTS['acts']} {row['name']}"} for row in services.acts_for(user.pk)]


def _identity(account: int) -> Proof | None:
    return Proof.objects.filter(kind=Proof.IDENTITY, account=account, withdrawn_at__isnull=True).order_by("-id").first()


def _name(account: int) -> dict | None:
    """The name for the code. An age is true after the document ran out, and so is the name."""
    return services.opened_person(_identity(account))


def make(user, what: str, organisation: str = "") -> dict:
    """{"what", "code", "url", "name", "text", "until"}"""
    row = next((row for row in choices(user) if row["what"] == what and row["organisation"] == (organisation if what == "acts" else "")), None)
    if row is None:
        raise services.Refused("There is no such proof to show. A code has your first name and an initial on it, from your identity check.")
    # An age and a name can be from two checks: the code is worth the weaker.
    strength = min((proof.strength for proof in (services.age_proof(user.pk) if what in ("age_16", "age_18") else None, _identity(user.pk)) if proof is not None), key=Proof.RANK.get)
    now = int(time.time())
    payload = {"s": what, "n": people.first_and_initial(_name(user.pk)), "l": strength, "t": now}
    if what == "acts":
        payload["o"] = services.mark(organisation)["name"]
    signed = _key_id(_public()) + "." + _b64(json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode())
    code = signed + "." + _b64(seal.signer().sign(CONTEXT + signed.encode()))
    audit(user, "verify.show", "account", str(user.pk), what=what, **({"organisation": organisation} if what == "acts" else {}))
    return {"what": f"{what}:{organisation}" if what == "acts" else what, "code": code, "url": hosts.verify_url("check", code), "name": payload["n"], "text": row["text"], "until": now + constants.SHOW_SECONDS}


# -------------------------------------------------------------------- checking

def check(code: str, now: float | None = None) -> Shown:
    """What a code says - when it is ours, whole, and not older than five
    minutes. Raises Refused with the reason, for whoever scanned it."""
    kid, _, rest = (code or "").partition(".")
    payload, _, signature = rest.partition(".")
    wrong = services.Refused("This is no code of UltraVerify's, or it was changed.")
    if not seal.configured() or len(code) > MOST or not payload or not signature:
        raise wrong
    public = _public()
    if kid != _key_id(public):
        raise services.Refused("This code is not signed by a key of UltraVerify's.")
    try:
        Ed25519PublicKey.from_public_bytes(public).verify(_unb64(signature), CONTEXT + f"{kid}.{payload}".encode())
        said = json.loads(_unb64(payload))
        shown = Shown(said["s"], said["n"], said["l"], int(said["t"]), said.get("o", ""))
    except (InvalidSignature, ValueError, KeyError, TypeError) as error:
        raise wrong from error
    if shown.what not in TEXTS:
        raise wrong
    age = (time.time() if now is None else now) - shown.at
    if age > constants.SHOW_SECONDS:
        raise services.Refused("This code is older than five minutes. Ask for a new one.")
    if age < -AHEAD:
        raise services.Refused("This code is from the future: one of the two clocks is wrong.")
    return shown
