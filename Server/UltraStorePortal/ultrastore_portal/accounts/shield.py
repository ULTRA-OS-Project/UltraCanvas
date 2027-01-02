"""UltraShield at the account's doors: limits that hold, and work before a mail.

Three pages take an e-mail address from anybody and send it a mail - making
an account, asking for the confirmation link again, asking for a new
password - and the first of them also writes an account into the database.
Before this module each was limited to a few an hour for one address and one
of the portal's worker processes, counted in that process's memory: three times as
many in practice, none at all from the next address, and nothing that kept
somebody from mailing one victim all day or filling the table with accounts.

So, counted in the database (accounts.models.Counted), the same for every
worker:

- **few mails to one address in a day** (ACCOUNT_MAILS_PER_ADDRESS_PER_DAY),
  whichever door and whoever asks - counted by the address typed, whether or
  not it is anybody's, so that the answer does not tell;
- **a household's requests are free** (ACCOUNT_REQUESTS_FREE_PER_HOUR for one
  network - an IPv4 /24, an IPv6 /56 - in an hour, the three doors together);
- **then each costs a puzzle**, the one ChatCube's relay asks before it makes
  an ID (Server/ChatCubeRelay/chatcube_relay/shield.py): a nonce - decimal
  digits, at most twenty - with SHA-256( SHA-256(challenge) || nonce )
  starting with `bits` zero bits. ACCOUNT_PUZZLE_BITS to start (18: a quarter
  of a million tries, which a browser's script does in a fraction of a
  second) and a bit more each time the network's requests past the free ones
  double, up to ACCOUNT_PUZZLE_MAX_BITS. The page's script (portal.js) asks
  for it when the form is sent, solves it and sends the form with the
  solution; a browser without scripts is told so, and only then;
- **and an end**: ACCOUNT_REQUESTS_MOST_PER_HOUR for one network, puzzle or
  not. A flood from many networks - ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL in
  an hour in all - makes every request cost the starting puzzle.

The puzzle is a price, not proof of a person: a computer solves it, a larger
one faster. The challenge is this portal's signed word - for which door and
address, how hard, until when - under a key made from SECRET_KEY, so every
worker checks what any of them handed out and nothing is kept for it. A
solved one is good for that door and that address alone, as often as it is
shown: what it lets through is counted against the address again.

Signing in is counted here too (`sign_in`, `sign_in_failed`, `tries`):

- **ten tries in a quarter of an hour for one network at one account**, as
  before - but for the network, not the address, and in the database, not in
  one worker's memory;
- **an account that has had wrong passwords from anywhere** - SIGNIN_FREE_FAILURES
  in an hour, from however many networks - costs every further try the
  puzzle, a bit harder each time the wrong ones double. Never a lock: a
  stranger who guesses cannot keep the owner out, whose browser computes for
  a moment; the stranger computes for every guess. A sign-in's puzzle is
  good once;
- **a network that gets many passwords wrong**, whichever accounts
  (SIGNIN_NETWORK_FREE_FAILURES in an hour), costs the same, and at
  SIGNIN_NETWORK_MOST_FAILURES is refused for the hour.

Every other limit of the portal that is a number of times in a stretch of
time is counted here as well (`over`): what web/utils.py's too_many slows
down for one address - orders, reports, reviews, affiliate links and codes,
uploads, recovery keys - the wrong secrets of a service at the sign-in
service (identity/views.py), the clicks on one advertisement and each
showing of one, counted once (promote/services.py). They were counters in
one worker's memory too. An address is counted as `place_of` says - an IPv6
address as its /64 - and what is a guess (a phone's code, a recovery key) by
its network, as the sign-in is (`tries`).

Version: 0.3.0 - over: the limits of the pages and the API are counted here; remembering, again: a try a request's rollback took away is counted again; place_of: an IPv6 address is counted as its /64
Version: 0.2.0 - signing in: sign_in, sign_in_failed, tries
Version: 0.1.0
"""

from __future__ import annotations

import base64
import contextlib
import contextvars
import datetime as dt
import hashlib
import hmac
import ipaddress
import json
import secrets
import time
from dataclasses import dataclass

from django.conf import settings
from django.utils import timezone

from .models import Counted

HOUR, DAY = 3600, 24 * 3600
PUZZLE_SECONDS = 600
MAX_NONCE_CHARS = 20
DOORS = ("signup", "resend", "reset")
SIGN_IN = "signin"
QUARTER = 15 * 60


def _key(purpose: str) -> bytes:
    return hmac.new(settings.SECRET_KEY.encode(), ("ultrashield " + purpose).encode(), hashlib.sha256).digest()


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def network_of(address: str) -> str:
    """The network an address is counted with: a home or an office is one
    asker, whichever of its addresses a request comes from."""
    try:
        ip = ipaddress.ip_address(address)
    except ValueError:
        return address
    if ip.version == 6 and ip.ipv4_mapped:
        ip = ip.ipv4_mapped
    return str(ipaddress.ip_network(f"{ip}/{24 if ip.version == 4 else 56}", strict=False))


def place_of(address: str) -> str:
    """Who an address is counted as where one address is one asker: an IPv4
    address is itself, an IPv6 address is its /64 - what one subscriber is
    given and takes a new address from whenever it likes, so that counting
    each of them alone would count nothing."""
    try:
        ip = ipaddress.ip_address(address)
    except ValueError:
        return address
    if ip.version == 6 and ip.ipv4_mapped:
        ip = ip.ipv4_mapped
    if ip.version == 4:
        return str(ip)
    return str(ipaddress.IPv6Network((int(ip) >> 64 << 64, 64)))


def digest(text: str) -> str:
    """What is counted by, in place of a network or an address itself."""
    return hmac.new(_key("counted"), text.encode(), hashlib.sha256).hexdigest()


# ---- counting -----------------------------------------------------------------

def count(what: str, key: str, seconds: int) -> int:
    return Counted.objects.filter(what=what, key=key, at__gt=timezone.now() - dt.timedelta(seconds=seconds)).count()


_remembered: contextvars.ContextVar[list | None] = contextvars.ContextVar("shield_remembered", default=None)


def note(what: str, key: str) -> Counted:
    row = Counted.objects.create(what=what, key=key)
    remembered = _remembered.get()
    if remembered is not None:
        remembered.append((row.what, row.key, row.at))
    return row


@contextlib.contextmanager
def remembering():
    """What is counted inside is remembered, so that `again` can count it
    once more. For a request whose transaction is rolled back when it is
    refused (api/feedback.py's route): a try that was refused is a try, and
    the rollback takes its row with everything else the request wrote."""
    token = _remembered.set([])
    try:
        yield _remembered.get()
    finally:
        _remembered.reset(token)


def again(remembered: list) -> None:
    """Counts what a rolled-back transaction took away, as of when it happened."""
    if remembered:
        Counted.objects.bulk_create([Counted(what=what, key=key, at=at) for what, key, at in remembered])


def over(what: str, name: str, limit: int, seconds: int) -> bool:
    """Whether `name` has done `what` `limit` times in the window already.
    If not, this time is counted. Every limit of the portal that is a number
    of times in a stretch of time is this: the sign-in's tries (`tries`) and
    what the pages and the API slow down for one address (web/utils.py's
    too_many).

    Counted first and written only when allowed: what is refused costs one
    read and leaves no row, so a flood writes at most `limit` rows for a name
    in a window. The price is that requests that arrive in the same instant,
    one for each worker, can each be the last one allowed. A name of a limit
    (`what`) has one window wherever it is asked: rows older than it are
    removed here, now and then."""
    what = what[:24]
    if count(what, name, seconds) >= limit:
        return True
    if note(what, name).pk % 256 == 0:
        Counted.objects.filter(what=what, at__lt=timezone.now() - dt.timedelta(seconds=seconds)).delete()
    return False


def prune() -> int:
    """Rows no limit looks back to any more. Called with a request now and then."""
    return Counted.objects.filter(at__lt=timezone.now() - dt.timedelta(days=2)).delete()[0]


# ---- the puzzle ------------------------------------------------------------------

def leading_zero_bits(value: bytes) -> int:
    bits = 0
    for byte in value:
        if byte == 0:
            bits += 8
            continue
        return bits + 8 - byte.bit_length()
    return bits


def work(challenge: str, nonce: str) -> bytes:
    return hashlib.sha256(hashlib.sha256(challenge.encode()).digest() + nonce.encode()).digest()


def solve(challenge: str, bits: int) -> str:
    """By trying, as the page's script does: for the tests."""
    seed = hashlib.sha256(challenge.encode()).digest()
    counter = 0
    while leading_zero_bits(hashlib.sha256(seed + str(counter).encode()).digest()) < bits:
        counter += 1
    return str(counter)


def puzzle(subject: str, bits: int) -> dict:
    payload = _b64(json.dumps({"v": 1, "for": subject, "bits": bits, "exp": int(time.time()) + PUZZLE_SECONDS,
                               "salt": _b64(secrets.token_bytes(9))}, separators=(",", ":")).encode())
    mac = _b64(hmac.new(_key("puzzle"), payload.encode(), hashlib.sha256).digest())
    return {"challenge": payload + "." + mac, "bits": bits, "algorithm": "sha256", "expires_in": PUZZLE_SECONDS}


def solved(challenge: str, nonce: str, subject: str) -> bool:
    """Whether `nonce` solves a puzzle this portal made for `subject` that has not run out."""
    payload, dot, mac = (challenge or "").partition(".")
    if not dot or not hmac.compare_digest(mac, _b64(hmac.new(_key("puzzle"), payload.encode(), hashlib.sha256).digest())):
        return False
    try:
        said = json.loads(_unb64(payload))
        bits, expires, whose = int(said["bits"]), int(said["exp"]), said["for"]
    except (ValueError, TypeError, KeyError):
        return False
    if whose != subject or expires < time.time():
        return False
    if not nonce or len(nonce) > MAX_NONCE_CHARS or not nonce.isascii() or not nonce.isdigit():
        return False
    return leading_zero_bits(work(challenge, nonce)) >= bits


def bits_wanted(asked: int, everywhere: int) -> int:
    """How hard the puzzle is for a network that made `asked` requests (or
    was handed that many puzzles) in the last hour, when `everywhere` were
    made in all; 0 for none."""
    if settings.ACCOUNT_PUZZLE == "off":
        return 0
    over = max(0, asked - settings.ACCOUNT_REQUESTS_FREE_PER_HOUR + 1)
    flooded = 0 < settings.ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL <= everywhere
    if over == 0 and not flooded and settings.ACCOUNT_PUZZLE != "always":
        return 0
    return min(settings.ACCOUNT_PUZZLE_MAX_BITS, settings.ACCOUNT_PUZZLE_BITS + over.bit_length())


# ---- a door --------------------------------------------------------------------------

@dataclass
class Answer:
    """What a door says to a request: `open` - go on, it is counted; else
    `refused`, words for the person; and with `puzzle`, what to solve first."""
    open: bool = False
    refused: str = ""
    puzzle: dict | None = None


def _subject(door: str, email: str) -> str:
    return f"{door}:{email.strip().lower()}"


def _standing(door: str, email: str, address: str):
    network = digest("network " + network_of(address))
    mailbox = digest("mailbox " + email.strip().lower())
    asked = count("door", network, HOUR)
    if asked >= settings.ACCOUNT_REQUESTS_MOST_PER_HOUR:
        return network, mailbox, 0, "Too many requests came from this network. Try again in an hour."
    if count("mail", mailbox, DAY) >= settings.ACCOUNT_MAILS_PER_ADDRESS_PER_DAY:
        return network, mailbox, 0, "Enough mail went to this address today. Try again tomorrow."
    bits = bits_wanted(max(asked, count("puzzle", network, HOUR)), count("door", "", HOUR))
    return network, mailbox, bits, ""


def ask(door: str, email: str, address: str) -> Answer:
    """What the page's script asks before it sends the form: the puzzle this
    request will need, if any. Handing one out is counted, or a thousand
    asked for while they are cheap would be worth a thousand requests."""
    network, _, bits, refused = _standing(door, email, address)
    if refused or not bits:
        return Answer(open=not refused, refused=refused)
    note("puzzle", network)
    return Answer(puzzle=puzzle(_subject(door, email), bits))


def enter(door: str, email: str, address: str, challenge: str = "", nonce: str = "") -> Answer:
    """A request at a door, with the solution it carries. Open: it is
    counted - for the network, for the address, and in all - and goes on."""
    network, mailbox, bits, refused = _standing(door, email, address)
    if refused:
        return Answer(refused=refused)
    if bits and not solved(challenge, nonce, _subject(door, email)):
        return Answer(refused="Before this goes on, your browser has to do a short calculation, which keeps people from "
                              "doing it by the thousand. It did not: turn on JavaScript for this page, or try again in "
                              "an hour.", puzzle=puzzle(_subject(door, email), bits))
    note("door", network)
    note("door", "")
    note("mail", mailbox)
    if secrets.randbelow(50) == 0:
        prune()
    return Answer(open=True)


# ---- signing in ----------------------------------------------------------------------

TOO_MANY_TRIES = "Too many attempts. Wait fifteen minutes and try again."


def tries(what: str, key: str, address: str, limit: int, seconds: int) -> bool:
    """Whether this network did `what` (at `key`: an account, a profile)
    `limit` times in the window already; if not, this time is counted. What
    web/utils.py's too_many says of one address, said of its network."""
    return over(what, digest(f"{what} {network_of(address)} {key}"), limit, seconds)


def _sign_in_bits(name: str, network: str) -> int:
    """How hard the puzzle before a try at `name` from `network` is; 0: none."""
    if settings.ACCOUNT_PUZZLE == "off":
        return 0
    over = max(count("signin-wrong", digest("account " + name), HOUR) - settings.SIGNIN_FREE_FAILURES + 1,
               count("signin-wrong", network, HOUR) - settings.SIGNIN_NETWORK_FREE_FAILURES + 1, 0)
    if over == 0 and settings.ACCOUNT_PUZZLE != "always":
        return 0
    return min(settings.ACCOUNT_PUZZLE_MAX_BITS, settings.ACCOUNT_PUZZLE_BITS + over.bit_length())


def ask_sign_in(name: str, address: str) -> Answer:
    """What the page's script asks before it sends the sign-in form."""
    name = name.strip().lower()
    bits = _sign_in_bits(name, digest("network " + network_of(address)))
    return Answer(puzzle=puzzle(_subject(SIGN_IN, name), bits)) if bits else Answer(open=True)


def sign_in(name: str, address: str, challenge: str = "", nonce: str = "") -> Answer:
    """A try at signing in as `name`, before the password is looked at."""
    name = name.strip().lower()
    network = digest("network " + network_of(address))
    if count("signin-wrong", network, HOUR) >= settings.SIGNIN_NETWORK_MOST_FAILURES:
        return Answer(refused="Too many wrong passwords came from this network. Try again in an hour.")
    if tries(SIGN_IN, name, address, settings.SIGNIN_TRIES, QUARTER):
        return Answer(refused=TOO_MANY_TRIES)
    bits = _sign_in_bits(name, network)
    if bits:
        # Good once: or one solution would pay for ten minutes of guesses.
        spent = digest("spent " + (challenge or ""))
        if not solved(challenge, nonce, _subject(SIGN_IN, name)) or count("spent", spent, PUZZLE_SECONDS + 60):
            return Answer(refused="Wrong passwords were tried here, so before another try your browser has to do a short "
                                  "calculation - which costs whoever is guessing far more than you. It did not: turn on "
                                  "JavaScript for this page, or reset the password.",
                          puzzle=puzzle(_subject(SIGN_IN, name), bits))
        note("spent", spent)
    return Answer(open=True)


def sign_in_failed(name: str, address: str) -> None:
    """The password was wrong: counted for the account, wherever it came
    from, and for the network, whichever account it was."""
    note("signin-wrong", digest("account " + name.strip().lower()))
    note("signin-wrong", digest("network " + network_of(address)))
