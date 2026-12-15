"""The catalogue's signature: Ed25519 over the exact bytes of catalog.json.

The same scheme as the UltraStore catalogue (Apps/UltraStore/core/Verifier.h,
Server/UltraStorePortal/ultrastore_portal/store/catalog.py): a 32-byte seed
is the private key, `catalog.json.sig` holds the 64-byte signature as 128 hex
digits, and the client trusts the public keys built into it. The seed never
enters the repository: it comes from the environment
(FONTMIRROR_SIGNING_SEED, 64 hex digits) or a file only the publishing
account can read.
"""

from __future__ import annotations

import os
from pathlib import Path

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
from cryptography.hazmat.primitives.serialization import Encoding, NoEncryption, PrivateFormat, PublicFormat

__all__ = ["SigningKey", "load_signing_key", "verify_signature", "SEED_ENVIRONMENT"]

SEED_ENVIRONMENT = "FONTMIRROR_SIGNING_SEED"


class SigningKey:
    def __init__(self, seed: bytes) -> None:
        if len(seed) != 32:
            raise ValueError("an Ed25519 seed is 32 bytes (64 hex digits)")
        self._key = Ed25519PrivateKey.from_private_bytes(seed)
        self._seed = seed

    @classmethod
    def generate(cls) -> "SigningKey":
        key = Ed25519PrivateKey.generate()
        return cls(key.private_bytes(Encoding.Raw, PrivateFormat.Raw, NoEncryption()))

    @classmethod
    def from_hex(cls, text: str) -> "SigningKey":
        try:
            return cls(bytes.fromhex(text.strip()))
        except ValueError as error:
            raise ValueError("the signing seed is not 64 hex digits") from error

    @property
    def seed_hex(self) -> str:
        return self._seed.hex()

    @property
    def public_hex(self) -> str:
        return self._key.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw).hex()

    def sign_hex(self, data: bytes) -> str:
        return self._key.sign(data).hex()


def load_signing_key(seed_file: str | None = None) -> SigningKey | None:
    """The key from `seed_file`, else from the environment; None when neither
    names one."""
    if seed_file:
        return SigningKey.from_hex(Path(seed_file).read_text(encoding="ascii"))
    seed = os.environ.get(SEED_ENVIRONMENT, "").strip()
    return SigningKey.from_hex(seed) if seed else None


def verify_signature(data: bytes, signature_text: str, public_hex: str) -> bool:
    """Whether `signature_text` (hex) is a signature of `data` by that key."""
    try:
        key = Ed25519PublicKey.from_public_bytes(bytes.fromhex(public_hex.strip()))
        key.verify(bytes.fromhex(signature_text.strip()), data)
        return True
    except (ValueError, InvalidSignature):
        return False
