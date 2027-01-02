"""Identities: an Ed25519 public key, and the user id derived from it.

The user id is the lowercase hex of the first 16 bytes of SHA-256 of the
public key, so nobody can claim an id without the matching key, and the
relay never chooses one. The ID's key registers the ID and signs the list of
its devices (devices.py); a device signs in, and publishes the keys for new
sessions, with a key of its own."""

from __future__ import annotations

import base64
import binascii
import hashlib

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey

REGISTER_CONTEXT = b"chatcube-register-v1\n"
LOGIN_CONTEXT = b"chatcube-login-v2\n"
PREKEY_CONTEXT = b"chatcube-prekey-v1\n"
RECOVER_CONTEXT = b"chatcube-recover-v1\n"
DELETE_CONTEXT = b"chatcube-delete-v1\n"


def decode_b64(value: str) -> bytes | None:
    try:
        return base64.b64decode(value, validate=True)
    except (binascii.Error, ValueError, TypeError):
        return None


def user_id_for(public_key: bytes) -> str:
    return hashlib.sha256(public_key).digest()[:16].hex()


def verify(public_key: bytes, message: bytes, signature: bytes) -> bool:
    if len(public_key) != 32 or len(signature) != 64:
        return False
    try:
        Ed25519PublicKey.from_public_bytes(public_key).verify(signature, message)
        return True
    except (InvalidSignature, ValueError):
        return False


def register_message(public_key_b64: str, display_name: str) -> bytes:
    return REGISTER_CONTEXT + public_key_b64.encode() + b"\n" + display_name.encode("utf-8")


def login_message(nonce_b64: str, device: str) -> bytes:
    """What a device signs, with its own key, to sign in."""
    return LOGIN_CONTEXT + nonce_b64.encode() + b"\n" + device.encode()


def recover_message(nonce_b64: str, address: str) -> bytes:
    """What a computer that has the ID's key, and is none of the ID's
    devices, signs with it to ask for the link that makes it the main one."""
    return RECOVER_CONTEXT + nonce_b64.encode() + b"\n" + address.encode("utf-8")


def delete_message(nonce_b64: str, user_id: str) -> bytes:
    """What the ID's own key signs to have the ID deleted. The relay keeps the
    signature: the ID's other devices check it before they forget the ID."""
    return DELETE_CONTEXT + nonce_b64.encode() + b"\n" + user_id.encode()


def prekey_message(user_id: str, prekeys: dict) -> bytes:
    """What a device signs of the keys others begin a session with it
    (Plugins/UltraIM/direct/DirectRatchet.h). `user_id` is the hash of the
    signing key, as an ID's is of its own: here a device's key."""
    return PREKEY_CONTEXT + "\n".join(
        [user_id, prekeys["id"], str(prekeys["created"]), prekeys["x"], prekeys["k"]]).encode()


def prekeys_hold(public_key: bytes, prekeys: dict) -> bool:
    """Whether they are keys - X25519 and ML-KEM-768 - and signed with
    `public_key`, the key of the device that publishes them."""
    exchange, kem, signature = (decode_b64(prekeys[name]) for name in ("x", "k", "sig"))
    return (exchange is not None and len(exchange) == 32 and kem is not None and len(kem) == 1184
            and signature is not None
            and verify(public_key, prekey_message(user_id_for(public_key), prekeys), signature))
