# Server/ChatCubeRelay/chatcube_relay/shield.py
# UltraShield: the puzzle a computer solves before the relay makes it an ID
# Version: 1.19.0
# Last Modified: 2026-12-30
# Author: UltraCanvas Framework
"""UltraShield: work before an ID.

A ChatCube ID is a key, and a key costs nothing to make - so somebody who
wants a hundred thousand IDs (to fill the relay's database, to write to
strangers from a new name every minute, to use whatever an ID is given) just
makes them. A picture puzzle would stop that, and would stop ChatCube too: it
has no browser, and its owner did nothing to deserve one.

So the price is computing. When a network asks for more IDs than a household
has, the relay answers `428 puzzle_required` with a **puzzle**, and makes the
ID only for a request that carries its solution:

    challenge   what the relay signed: for which ID, how hard, until when
    bits        how many leading bits of the hash must be zero
    algorithm   "sha256"
    expires_in  seconds

The solution is a `nonce` - decimal digits, at most 20 - with

    SHA-256( SHA-256(challenge) || nonce )   starting with `bits` zero bits

(`challenge` and `nonce` as their ASCII bytes; the inner digest as its 32 raw
bytes, so that a try is one block of SHA-256 whatever the challenge's length).
Finding one takes 2^bits tries on average; checking one takes two hashes.
Every bit more doubles the work, and the relay asks for a bit more each time
a network's count of IDs doubles: a person who makes an ID notices nothing,
and a thousand IDs an hour cost hours of computing.

What a puzzle is not: proof of a person. A computer solves it, which is the
point - and a larger computer solves it faster. It puts a price on an ID; it
does not make IDs scarce. What an ID may do without anyone's consent stays
bounded where it always was: messages to strangers, and so on (README).

The challenge is stateless: `<payload>.<mac>`, the payload the JSON of
{v, for, bits, exp, salt} and the MAC an HMAC-SHA-256 under a key the relay
makes at its start. Nothing is kept for a puzzle handed out; one from before
a restart is refused, and the client asks again. A solved puzzle is good for
the ID it names and for nothing else, as often as it is shown - registering
an ID that exists changes nothing.
"""

from __future__ import annotations

import base64
import hashlib
import hmac
import ipaddress
import json
import secrets
import time

ALGORITHM = "sha256"
MAX_NONCE_CHARS = 20


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def network_of(address: str) -> str:
    """The network an address is counted with: a home or an office is one
    asker, whichever of its addresses a request comes from. An IPv4 /24, an
    IPv6 /56 (what a provider gives one customer); anything else as it is."""
    try:
        ip = ipaddress.ip_address(address)
    except ValueError:
        return address
    if ip.version == 6 and ip.ipv4_mapped:
        ip = ip.ipv4_mapped
    prefix = 24 if ip.version == 4 else 56
    return str(ipaddress.ip_network(f"{ip}/{prefix}", strict=False))


def leading_zero_bits(digest: bytes) -> int:
    bits = 0
    for byte in digest:
        if byte == 0:
            bits += 8
            continue
        return bits + 8 - byte.bit_length()
    return bits


def work(challenge: str, nonce: str) -> bytes:
    """The hash a solution is judged by."""
    return hashlib.sha256(hashlib.sha256(challenge.encode()).digest() + nonce.encode()).digest()


def solve(challenge: str, bits: int, start: int = 0) -> str:
    """A nonce that solves the puzzle, by trying: for the tests, and for a
    client written in Python. (ChatCube's own solver is DirectPuzzle.cpp.)"""
    seed = hashlib.sha256(challenge.encode()).digest()
    counter = start
    while True:
        nonce = str(counter)
        if leading_zero_bits(hashlib.sha256(seed + nonce.encode()).digest()) >= bits:
            return nonce
        counter += 1


def bits_wanted(asked: int, everywhere: int, free: int, free_everywhere: int, base: int, most: int) -> int:
    """How hard the puzzle is for a network that was made `asked` IDs (or
    handed that many puzzles) in the last hour, when `everywhere` were made
    in all. 0: none - the network's first few are free while the relay as a
    whole is not being flooded. Then `base`, and a bit more each time the
    count past the free ones doubles: 1, 2, 4, 8... more IDs cost 2, 4, 8,
    16... times the work each."""
    over = max(0, asked - free + 1)
    flooded = free_everywhere > 0 and everywhere >= free_everywhere
    if over == 0 and not flooded:
        return 0
    return min(most, base + over.bit_length())


class Shield:
    """Makes and checks the puzzles of one relay."""

    def __init__(self, ttl: int = 600) -> None:
        self.ttl = ttl
        self._key = secrets.token_bytes(32)

    def _mac(self, payload: str) -> str:
        return _b64(hmac.new(self._key, payload.encode(), hashlib.sha256).digest())

    def puzzle(self, subject: str, bits: int, now: float | None = None) -> dict:
        """A puzzle of `bits` for `subject` (the ID to be made)."""
        now = time.time() if now is None else now
        payload = _b64(json.dumps({"v": 1, "for": subject, "bits": bits, "exp": int(now) + self.ttl,
                                   "salt": _b64(secrets.token_bytes(9))}, separators=(",", ":")).encode())
        return {"challenge": payload + "." + self._mac(payload), "bits": bits, "algorithm": ALGORITHM,
                "expires_in": self.ttl}

    def solved(self, challenge: str, nonce: str, subject: str, now: float | None = None) -> str:
        """"" when `nonce` solves a puzzle this relay made for `subject` that
        has not run out; else why not, for the log and the answer."""
        now = time.time() if now is None else now
        payload, dot, mac = (challenge or "").partition(".")
        if not dot or not hmac.compare_digest(mac, self._mac(payload)):
            return "not a puzzle of this relay"
        try:
            said = json.loads(_unb64(payload))
            bits, expires, whose = int(said["bits"]), int(said["exp"]), said["for"]
        except (ValueError, TypeError, KeyError):
            return "not a puzzle of this relay"
        if whose != subject:
            return "the puzzle was made for another ID"
        if expires < now:
            return "the puzzle has run out"
        if not nonce or len(nonce) > MAX_NONCE_CHARS or not nonce.isascii() or not nonce.isdigit():
            return "the solution is not a number"
        if leading_zero_bits(work(challenge, nonce)) < bits:
            return "that does not solve the puzzle"
        return ""
