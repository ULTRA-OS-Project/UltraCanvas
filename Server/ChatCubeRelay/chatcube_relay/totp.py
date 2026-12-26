# Server/ChatCubeRelay/chatcube_relay/totp.py
# The codes of an authenticator app (TOTP, RFC 6238), checked by the relay
# Version: 1.14.0
# Last Modified: 2026-12-26
# Author: UltraCanvas Framework
"""The codes of an authenticator app, checked here.

An owner may have an emergency logout confirmed by the code of an
authenticator instead of a link e-mailed to them (see the README, *Logging a
device out*). That takes an authenticator the relay can check, so the relay
keeps its secret - sealed with the recovery key, as the recovery copy is.

The codes are the ones every authenticator app makes: HMAC-SHA-1 over the
number of the half minute, six digits (RFC 6238 with RFC 4226's truncation).
A code is taken for the half minute it is typed in and for the one before and
after it, for clocks that are not quite right. `verify` answers the half
minute a code belongs to, so that whoever asks can take each code once (the
store does: `take_authenticator_step`).
"""

from __future__ import annotations

import base64
import hashlib
import hmac
import struct

STEP_SECONDS = 30
DIGITS = 6
WINDOW = 1                      # half minutes before and after the present one
MIN_SECRET_BYTES = 10           # 80 bits: the least an authenticator's key is
MAX_SECRET_BYTES = 64


def decode_secret(text: str) -> bytes | None:
    """The key as an authenticator app shows and reads it: Base32, in any
    case, with or without spaces, hyphens and padding. None for anything
    else, and for a key too short to be one."""
    if type(text) is not str:
        return None
    compact = "".join(ch for ch in text.upper() if ch not in " -=\t")
    if not compact or len(compact) > 2 * MAX_SECRET_BYTES:
        return None
    try:
        secret = base64.b32decode(compact + "=" * (-len(compact) % 8))
    except (ValueError, TypeError):
        return None
    return secret if MIN_SECRET_BYTES <= len(secret) <= MAX_SECRET_BYTES else None


def step_of(now: float) -> int:
    return int(now) // STEP_SECONDS


def code_at(secret: bytes, step: int) -> str:
    mac = hmac.new(secret, struct.pack(">Q", step), hashlib.sha1).digest()
    at = mac[-1] & 0x0F
    number = struct.unpack(">I", mac[at:at + 4])[0] & 0x7FFFFFFF
    return str(number % 10 ** DIGITS).zfill(DIGITS)


def verify(secret: bytes, code: str, now: float) -> int | None:
    """The half minute `code` is the code of - one within WINDOW of `now` -
    or None. Spaces in what was typed do not count."""
    if type(code) is not str:
        return None
    typed = "".join(code.split())
    # Six of the digits 0-9: other scripts' digits are digits to Python too,
    # and are no code.
    if len(typed) != DIGITS or not typed.isascii() or not typed.isdigit():
        return None
    present = step_of(now)
    found = None
    # Every candidate is compared, so that how long it takes says nothing.
    for step in range(present - WINDOW, present + WINDOW + 1):
        if hmac.compare_digest(code_at(secret, step), typed) and found is None:
            found = step
    return found
