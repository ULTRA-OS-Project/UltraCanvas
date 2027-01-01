"""What UltraVerify keeps that nobody reads by looking into the database.

The name and the birthday of a checked person, and the key of every paper
sent in, are sealed with VERIFY_KEY (AES-256-GCM, with what they belong to as
associated data, so that a value moved to another row does not open there).
The key is in no database. It is UltraVerify's own, not the escrow key of the
recovery keys (identity/recovery.py), so that whoever runs one of the two
does not hold the other.

    configured   whether there is a key
    seal, unseal
    person_hash  one person, one value: the same for the same name, birthday
                 and country, and worth nothing without the key
    phone_hash, name_hash, code_hash
                 the same for a phone number, a displayed name, a texted code
    signer       the key the codes are signed with that people show (show.py)

Without the key nothing here opens, and nothing else stops working.

Version: 0.2.0 - phone_hash, name_hash, code_hash, signer
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import hashlib
import hmac
import secrets

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from django.conf import settings

from .names import plain


class SealError(Exception):
    """Its words are for an operator."""


def configured() -> bool:
    return bool(settings.VERIFY_KEY)


def _key(what: str) -> bytes:
    """A key for one use, derived from the one key there is."""
    if not settings.VERIFY_KEY:
        raise SealError("UltraVerify has no key (ULTRASTORE_PORTAL_VERIFY_KEY): nothing can be sealed or opened")
    return hmac.new(bytes.fromhex(settings.VERIFY_KEY), f"ultraverify {what}".encode(), hashlib.sha256).digest()


def seal(belongs_to: str, data: bytes) -> str:
    nonce = secrets.token_bytes(12)
    return "v1$" + nonce.hex() + "$" + AESGCM(_key("seal")).encrypt(nonce, data, belongs_to.encode()).hex()


def unseal(belongs_to: str, sealed: str) -> bytes | None:
    """The data; None when it was sealed with another key or for something
    else, or is no sealed value at all."""
    key = _key("seal")
    try:
        kind, nonce, body = sealed.split("$")
        if kind != "v1":
            return None
        return AESGCM(key).decrypt(bytes.fromhex(nonce), bytes.fromhex(body), belongs_to.encode())
    except (ValueError, InvalidTag):
        return None


def person_hash(name: str, birthday: dt.date, country: str) -> str:
    """Two accounts with the same value are most likely one person. The
    order of the names does not count: documents differ in it."""
    said = "|".join([" ".join(sorted(plain(name).split())), birthday.isoformat(), country.strip().upper()])
    return hmac.new(_key("person"), said.encode(), hashlib.sha256).hexdigest()


def _hash(what: str, said: str) -> str:
    return hmac.new(_key(what), said.encode(), hashlib.sha256).hexdigest()


def phone_hash(number: str) -> str:
    return _hash("phone", "".join(c for c in number if c.isdigit()))


def name_hash(name: str) -> str:
    return _hash("name", plain(name))


def code_hash(belongs_to: str, code: str) -> str:
    return _hash("code", f"{belongs_to}|{code}")


def signer() -> Ed25519PrivateKey:
    """Made from the one key there is, like the others: nothing more to keep
    or to lose. Another VERIFY_KEY is another signer, and the codes of the
    last five minutes are refused."""
    return Ed25519PrivateKey.from_private_bytes(_key("show"))
