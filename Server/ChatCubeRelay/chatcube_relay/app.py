"""The HTTP and WebSocket API of the ChatCube relay.

REST for everything that is a request (accounts, contacts, groups, the
offline queue, TURN credentials, the Telegram application's keys); one WebSocket per signed-in device for
what is pushed (presence, typing, P2P signalling, new queued messages, a
contact added by someone else).
The relay forwards signalling payloads and stores envelopes without reading
either: both are end-to-end protected by the clients."""

from __future__ import annotations

import asyncio
import base64
import hashlib
import hmac
import json
import logging
import re
import secrets
import time
import urllib.parse
from contextlib import asynccontextmanager
from dataclasses import dataclass
from typing import Any

from fastapi import Depends, FastAPI, Header, HTTPException, Request, WebSocket, WebSocketDisconnect
from fastapi.responses import HTMLResponse, JSONResponse
from pydantic import BaseModel, Field, field_validator

from . import __version__
from .config import Settings
from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

from . import devices, pages, plans, reports, roster, shield, totp
from .identity import (decode_b64, delete_message, login_message, prekeys_hold, recover_message, register_message,
                       user_id_for, verify)
from .notify import Notifier
from .database import Unavailable, Unstorable
from .store import GROUP_PREFIX, Report, Store, hash_token, normalize_email, normalize_phone

log = logging.getLogger("chatcube_relay")

# How long a client that asked for a link or a code waits for whether it went
# out: ChatCube gives up on an answer after 30 seconds.
SEND_WAIT_SECONDS = 20
HOUR, DAY, MONTH = 3600, 24 * 3600, 30 * 24 * 3600

# Plausible, not proven: an address is proven by the mail that reaches it.
EMAIL_PATTERN = re.compile(r"[^@\s]+@[^@\s]+\.[^@\s]+")
# International form: "+" and 7 to 15 digits (E.164), spaces, dashes and
# brackets as people write them.
PHONE_PATTERN = re.compile(r"\+[0-9 ()\-]{7,24}")

SIGNAL_KINDS = {"offer", "answer", "ice", "hangup", "call-invite", "call-accept", "call-reject",
                "call-update"}


# ============================================================================
# CONNECTED DEVICES
# ============================================================================

class Challenges:
    """The nonces handed out for a sign-in (POST /v1/login/challenge) until
    they are used or run out: nonce -> who it is for. Anybody may ask for
    one, so their number has an end - past `most` the oldest goes, which
    costs a sign-in only when that many were asked for in the moment between
    its challenge and its answer - and what ran out is dropped from the old
    end, not looked for through the whole table with every request."""

    def __init__(self, ttl: int, most: int) -> None:
        self.ttl, self.most = ttl, max(1, most)
        self._waiting: dict[str, tuple[str, float]] = {}      # in the order they were made, so by expiry

    def __len__(self) -> int:
        return len(self._waiting)

    def new(self, user_id: str, now: float | None = None) -> str:
        now = time.time() if now is None else now
        while self._waiting:
            oldest = next(iter(self._waiting))
            if self._waiting[oldest][1] >= now and len(self._waiting) < self.most:
                break
            del self._waiting[oldest]
        nonce = base64.b64encode(secrets.token_bytes(32)).decode()
        self._waiting[nonce] = (user_id, now + self.ttl)
        return nonce

    def pop(self, nonce: str, default=None):
        """(user_id, expiry) of a nonce, which is good for one attempt."""
        return self._waiting.pop(nonce, default)


class Hub:
    """The open WebSockets, by user and device. An ID may be signed in on
    several devices: what is pushed to the user reaches every one of them, a
    queued copy only the device it is for."""

    def __init__(self) -> None:
        self._sockets: dict[str, dict[str, set[WebSocket]]] = {}

    def add(self, user_id: str, device: str, ws: WebSocket) -> bool:
        """True when the user had no device connected."""
        first = user_id not in self._sockets
        self._sockets.setdefault(user_id, {}).setdefault(device, set()).add(ws)
        return first

    def remove(self, user_id: str, device: str, ws: WebSocket) -> bool:
        """True when it was the user's last connection."""
        devices = self._sockets.get(user_id)
        if not devices or ws not in devices.get(device, ()):
            return False
        devices[device].discard(ws)
        if not devices[device]:
            del devices[device]
        if not devices:
            del self._sockets[user_id]
            return True
        return False

    def is_online(self, user_id: str) -> bool:
        return user_id in self._sockets

    def is_device_online(self, user_id: str, device: str) -> bool:
        return device in self._sockets.get(user_id, {})

    @staticmethod
    async def _send(sockets, frame: dict[str, Any]) -> bool:
        sent = False
        for ws in list(sockets):
            try:
                await ws.send_json(frame)
                sent = True
            except Exception:  # a socket closing under us; its handler cleans up
                pass
        return sent

    async def send(self, user_id: str, frame: dict[str, Any]) -> bool:
        """To every device of the user."""
        return await self._send([ws for sockets in self._sockets.get(user_id, {}).values() for ws in sockets], frame)

    async def send_others(self, user_id: str, device: str, frame: dict[str, Any]) -> bool:
        """To every device of the user but `device`: what one of somebody's
        devices says to the others."""
        return await self._send([ws for of, sockets in self._sockets.get(user_id, {}).items() if of != device
                                 for ws in sockets], frame)

    async def send_device(self, user_id: str, device: str, frame: dict[str, Any]) -> bool:
        return await self._send(self._sockets.get(user_id, {}).get(device, ()), frame)

    async def close_device(self, user_id: str, device: str) -> None:
        """A device that left the list: its connections end."""
        for ws in list(self._sockets.get(user_id, {}).get(device, ())):
            try:
                await ws.close(code=4403)
            except Exception:
                pass

    async def close_user(self, user_id: str) -> None:
        """An ID that was deleted, or blocked: all of its connections end."""
        for device in list(self._sockets.get(user_id, {})):
            await self.close_device(user_id, device)


@dataclass(frozen=True)
class Session:
    """Who a request comes from: a user, and which of their devices."""
    user_id: str
    device: str


# ============================================================================
# REQUEST BODIES
# ============================================================================

class PuzzleAnswer(BaseModel):
    # The puzzle the relay handed out (shield.py), and the number that solves it.
    challenge: str = Field(min_length=8, max_length=512)
    nonce: str = Field(min_length=1, max_length=20)


class RegisterBody(BaseModel):
    public_key: str
    display_name: str = Field(min_length=1, max_length=64)
    signature: str
    # 1.19.0: the solution of the puzzle a 428 `puzzle_required` carried.
    puzzle: PuzzleAnswer | None = None


class ChallengeBody(BaseModel):
    user_id: str


class LoginBody(BaseModel):
    user_id: str
    # Which of the user's devices signs in, with its own key (relay 1.11).
    # Left out by a ChatCube from before devices, which is asked to update.
    device: str | None = Field(default=None, max_length=32)
    nonce: str
    signature: str
    # The client asks its owner before it lets someone new in (ChatCube 0.2):
    # who adds this user waits for that. Without it an add works both ways.
    requests: bool = False


class ProfileBody(BaseModel):
    # Each left out stays as it is; "" removes the e-mail or the phone. The
    # e-mail and the phone are kept to recover the account with, for its
    # owner alone (GET /v1/profile), never in what others see of the user.
    display_name: str | None = Field(default=None, min_length=1, max_length=64)
    email: str | None = Field(default=None, max_length=254)
    phone: str | None = Field(default=None, max_length=32)
    # Whether others are told when the user was last online (relay 1.7).
    share_last_seen: bool | None = None

    @field_validator("email")
    @classmethod
    def _email(cls, value: str | None) -> str | None:
        if value is None:
            return None
        value = value.strip()
        if value and not EMAIL_PATTERN.fullmatch(value):
            raise ValueError("not an e-mail address")
        return value

    @field_validator("phone")
    @classmethod
    def _phone(cls, value: str | None) -> str | None:
        if value is None:
            return None
        value = value.strip()
        digits = sum(c.isdigit() for c in value)
        if value and (not PHONE_PATTERN.fullmatch(value) or not 7 <= digits <= 15):
            raise ValueError("not a phone number in international form (+ and the digits)")
        return value


class VerifyBody(BaseModel):
    channel: str = Field(pattern="^(email|phone)$")
    code: str = Field(default="", max_length=16)


class EscrowBody(BaseModel):
    # The 64-byte Ed25519 secret key (seed and public key), base64.
    secret_key: str = Field(min_length=1, max_length=200)


class PlanBody(BaseModel):
    # The pass the owner's account gave for this ID (plans.py).
    plan_pass: str = Field(min_length=16, max_length=8192)


class RecoveryStartBody(BaseModel):
    # The ID's e-mail address - or its confirmed phone number, "+" and the
    # digits, for the link by SMS (1.19.0).
    address: str = Field(min_length=3, max_length=254)
    # From a computer that has the ID's key and is none of its devices
    # (1.17.0): which ID, and the key's signature over a challenge
    # (/v1/login/challenge) and the address, as identity.recover_message says.
    user_id: str | None = Field(default=None, max_length=64)
    nonce: str = Field(default="", max_length=128)
    signature: str = Field(default="", max_length=128)


class TermsBody(BaseModel):
    """The version of the terms of service the owner accepted ("1.0")."""
    version: str = Field(pattern=r"^[0-9]{1,4}(\.[0-9]{1,4}){0,3}$")


class DeleteBody(BaseModel):
    """Deleting the ID: a challenge (/v1/login/challenge) signed with the ID's
    own key, as identity.delete_message says, and - for an owner who has one -
    the code of their authenticator."""
    nonce: str = Field(max_length=128)
    signature: str = Field(max_length=128)
    code: str | None = Field(default=None, max_length=16)


class ReportedMessage(BaseModel):
    """A message the reporter chose to show, as they have it. Of a picture or
    a file there is its kind and what was written with it, never the thing."""
    message_id: str = Field(default="", max_length=64)
    sender: str = Field(default="", max_length=64)
    at: int = Field(default=0, ge=0, le=2 ** 53)           # milliseconds
    kind: str = Field(default="text", max_length=16)
    text: str = Field(default="", max_length=reports.MAX_TEXT)


class ReportBody(BaseModel):
    user_id: str | None = Field(default=None, max_length=64)
    group_id: str | None = Field(default=None, max_length=64)
    reason: str = Field(max_length=32)
    note: str = Field(default="", max_length=reports.MAX_NOTE)
    messages: list[ReportedMessage] = Field(default=[], max_length=reports.MAX_MESSAGES)


class RecoveryPollBody(BaseModel):
    recovery_id: str = Field(min_length=8, max_length=128)
    poll_token: str = Field(min_length=16, max_length=128)


class Prekeys(BaseModel):
    """What others begin a session with: signed by its owner, public."""
    id: str = Field(pattern="^[0-9a-f]{16}$")
    created: int = Field(ge=0, le=2 ** 53)          # milliseconds
    x: str = Field(max_length=64)                   # X25519, base64
    k: str = Field(max_length=2048)                 # ML-KEM-768, base64
    sig: str = Field(max_length=128)


class PrekeysBody(BaseModel):
    prekeys: Prekeys


class PrekeysQueryBody(BaseModel):
    ids: list[str] = Field(min_length=1, max_length=100)


def version_key(version: str) -> tuple[int, ...]:
    """"1.10" after "1.9", and "1" the same as "1.0"; "" before all."""
    parts = [int(p) for p in version.split(".")] if version else []
    while parts and parts[-1] == 0:
        parts.pop()
    return tuple(parts)


def new_code() -> str:
    return f"{secrets.randbelow(10 ** 6):06d}"


def digits_of(code: str) -> str:
    return "".join(c for c in code if c.isdigit())


class OutgoingMessage(BaseModel):
    to: str
    # The device of `to` this copy is sealed for.
    device: str = Field(min_length=1, max_length=32)
    message_id: str = Field(min_length=1, max_length=64)
    conversation: str = Field(min_length=1, max_length=128)
    envelope: str


class MessagesBody(BaseModel):
    messages: list[OutgoingMessage]


class AckBody(BaseModel):
    ids: list[int]


class GroupBody(BaseModel):
    title: str = Field(min_length=1, max_length=64)
    members: list[str] = []
    # A group with a signed member list (roster.py): its id, which follows
    # from its owner, and the first entry of its log.
    group_id: str | None = Field(default=None, max_length=64)
    entry: dict[str, Any] | None = None


class LogEntryBody(BaseModel):
    entry: dict[str, Any]


class DeviceEntryBody(BaseModel):
    """An entry of a device list (devices.py): the caller's own - or, with
    nobody signed in, the list of `user_id`: its first entry, or a new main
    device with the `main_token` an approved recovery gave."""
    entry: dict[str, Any]
    user_id: str | None = Field(default=None, max_length=64)
    main_token: str | None = Field(default=None, max_length=128)


class DeviceNameBody(BaseModel):
    name: str = Field(max_length=40)


class LogoutBody(BaseModel):
    # The authenticator's code, for an owner who has a logout confirmed by
    # one (relay 1.14). Left out, the confirming link is e-mailed.
    code: str | None = Field(default=None, max_length=16)


class BackInBody(LoginBody):
    code: str | None = Field(default=None, max_length=16)


class AuthenticatorBody(BaseModel):
    # The key as an authenticator app reads it (Base32), and the first code
    # the app shows for it: whoever registers it has it set up.
    secret: str = Field(max_length=160)
    code: str = Field(max_length=16)


# A pairing code (README: "Linking a device"): eight characters a person
# reads off one screen and types into another - none that look alike.
LINK_ALPHABET = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"
LINK_CODE_LENGTH = 8
LINK_FRAMES = 16                 # from each side of one pairing
LINK_FRAME_BYTES = 64 * 1024


def new_link_code() -> str:
    return "".join(secrets.choice(LINK_ALPHABET) for _ in range(LINK_CODE_LENGTH))


def link_code_of(typed: str) -> str:
    """A code as it was typed: with or without the dash, in any case."""
    return "".join(c for c in typed.upper() if c in LINK_ALPHABET)


@dataclass
class Pairing:
    """A new device and an ID's main device, talking before the new one can
    sign in. The relay carries their frames and reads none of them."""
    code: str
    token_digest: str               # of the token the new device holds
    expires: float
    user_id: str = ""               # the ID whose main device joined
    device: str = ""
    from_new: list[str] = None      # type: ignore[assignment]
    from_main: list[str] = None     # type: ignore[assignment]

    def __post_init__(self) -> None:
        self.from_new = []
        self.from_main = []


class LinkJoinBody(BaseModel):
    code: str | None = Field(default=None, max_length=32)
    link_id: str | None = Field(default=None, max_length=64)


class LinkFrameBody(BaseModel):
    # The new device proves itself with the token it was given; the main
    # device is signed in.
    token: str | None = Field(default=None, max_length=128)
    frame: str | None = Field(default=None, max_length=LINK_FRAME_BYTES)
    after: int = Field(default=0, ge=0)


class BlockMemberBody(BaseModel):
    """What takes the blocked member out, in a group with a signed list."""
    entry: dict[str, Any] | None = None


class MemberBody(BaseModel):
    user_id: str


class TitleBody(BaseModel):
    title: str = Field(min_length=1, max_length=64)


class GroupEditBody(BaseModel):
    """PATCH /v1/groups/{id}: what is given changes, what is left out stays."""
    title: str | None = Field(default=None, min_length=1, max_length=64)
    description: str | None = Field(default=None, max_length=500)


class PublicBody(BaseModel):
    public: bool


def user_json(user, online: bool | None = None) -> dict[str, Any]:
    out = {"user_id": user.user_id,
           "public_key": base64.b64encode(user.public_key).decode(),
           "display_name": user.display_name}
    if online is not None:
        out["presence"] = "online" if online else "offline"
        # Since when, for one who shares it (relay 1.7); left out, there is
        # nothing to say - and a client forgets what it had.
        if not online and user.last_seen:
            out["last_seen"] = user.last_seen
    return out


def group_json(group, log: list[dict[str, Any]] | None = None) -> dict[str, Any]:
    """`log_seq` is how far the group's signed log is (0: it has none), `log`
    its last entries: enough for a member who was there a moment ago."""
    return {"group_id": group.group_id, "conversation": GROUP_PREFIX + group.group_id,
            "title": group.title, "owner": group.owner, "members": group.members, "public": group.public,
            "description": group.description, "revision": group.revision,
            "log_seq": group.log_seq, "log": log or []}


def removed_json(before, after) -> dict[str, Any]:
    """What the member taken out is told: the group as it was, marked removed,
    at the revision the removal made - so a record from before it that
    arrives late does not put the group back."""
    revision = after.revision if after else before.revision + 1
    return {**group_json(before), "removed": True, "revision": revision}


# ============================================================================
# APPLICATION
# ============================================================================

def create_app(settings: Settings | None = None, notifier: Notifier | None = None) -> FastAPI:
    settings = settings or Settings.from_environment()
    notifier = notifier or Notifier(settings)
    store = Store(settings.database)
    recovery_key = decode_b64(settings.recovery_key) if settings.recovery_key else None
    if recovery_key is not None and len(recovery_key) != 32:
        raise ValueError("CHATCUBE_RELAY_RECOVERY_KEY must be 32 bytes, base64 (openssl rand -base64 32)")
    plan_checker = plans.PlanChecker(settings)
    puzzles = shield.Shield(settings.puzzle_ttl_seconds)
    if notifier.can_sms and not plan_checker.configured:
        log.warning("no phone number will be confirmed: an SMS sender is set, but not whose plans count "
                    "(CHATCUBE_RELAY_PLAN_ISSUER, the store's account address)")
    hub = Hub()
    challenges = Challenges(settings.challenge_ttl_seconds, settings.max_challenges)
    pairings: dict[str, Pairing] = {}                 # link id -> a device being linked
    # (user, public group) -> the messages posted there in the last minute, as
    # (time, message id): what public_posts_per_minute counts.
    public_posts: dict[tuple[str, str], list[tuple[float, str]]] = {}

    @asynccontextmanager
    async def lifespan(_app: FastAPI):
        def tidy():
            store.expire(settings.queue_ttl_seconds)
            pruned = {table: n for table, n in store.prune(settings.reports_kept_seconds).items() if n}
            if pruned:
                log.info("housekeeping: deleted %s", ", ".join(f"{n} from {t}" for t, n in pruned.items()))

        async def housekeeping():
            while True:
                await asyncio.sleep(3600)
                try:
                    await asyncio.to_thread(tidy)
                except Unavailable as e:
                    log.warning("housekeeping: %s - again in an hour", e)
        tidy()                                  # what expired while the relay was down
        if not (settings.turn_urls and settings.turn_secret):
            log.warning("no TURN server (CHATCUBE_RELAY_TURN_URLS, CHATCUBE_RELAY_TURN_SECRET): "
                        "calls between two different networks will not connect")

        async def watch_blocked():
            # The operator blocks an ID with a program of its own
            # (moderate.py), which ends its sign-ins; the connections it has
            # open are this process's to close.
            while True:
                await asyncio.sleep(settings.blocked_check_seconds)
                try:
                    suspended = store.suspended()
                except Unavailable:
                    continue
                for blocked, *_ in suspended:
                    if hub.is_online(blocked):
                        await hub.close_user(blocked)
        tasks = [asyncio.create_task(housekeeping()), asyncio.create_task(watch_blocked())]
        try:
            yield
        finally:
            for task in tasks:
                task.cancel()
            store.close()

    app = FastAPI(title="ChatCube relay", version=__version__, lifespan=lifespan)
    app.state.store = store
    app.state.hub = hub
    app.state.challenges = challenges

    @app.exception_handler(HTTPException)
    async def http_error(_request: Request, exc: HTTPException):
        # Errors are {"error", "error_description"} at the top level.
        content = exc.detail if isinstance(exc.detail, dict) else {"error": "error", "error_description": str(exc.detail)}
        return JSONResponse(status_code=exc.status_code, content=content)

    # A database server that is being restarted: the client asks again, as it
    # does when the relay is.
    @app.exception_handler(Unavailable)
    async def database_away(_request: Request, exc: Unavailable):
        log.error("%s", exc)
        return JSONResponse(status_code=503, content={
            "error": "unavailable", "error_description": "The relay's database does not answer - try again in a moment"})

    @app.exception_handler(Unstorable)
    async def not_a_value(_request: Request, _exc: Unstorable):
        return JSONResponse(status_code=400, content={
            "error": "invalid_value",
            "error_description": "A text holds a NUL character, or a number is too large to be kept"})

    def error(status: int, code: str, description: str) -> HTTPException:
        return HTTPException(status_code=status, detail={"error": code, "error_description": description})

    def session_of(authorization: str) -> Session | None:
        found = store.session(authorization[7:]) if authorization.startswith("Bearer ") else None
        return Session(*found) if found else None

    def current_session(authorization: str = Header(default="")) -> Session:
        if not authorization.startswith("Bearer "):
            raise error(401, "unauthorized", "Bearer token required")
        session = session_of(authorization)
        if not session:
            raise error(401, "unauthorized", "Session expired or unknown")
        return session

    def current_user(session: Session = Depends(current_session)) -> str:
        return session.user_id

    # ---- an ID chats once its e-mail address is confirmed (1.20.0) -------------
    # Until then it sends, calls, adds and joins nothing. What gets it there
    # stays open - its profile, another link, its devices, a recovery - and so
    # does what protects or ends it: blocks, reports, leaving a group,
    # deleting the ID. It still gets what others send it: nothing is lost.

    def waits_for_email(user_id: str) -> bool:
        return settings.require_email and notifier.can_email and not store.get_contacts(user_id).email_verified

    def confirm_first(user_id: str) -> None:
        if not waits_for_email(user_id):
            return
        if not store.get_contacts(user_id).email:
            raise error(403, "email_not_confirmed", "This ChatCube ID has no e-mail address yet. Give one in Edit "
                                                    "profile and open the link e-mailed to it - then you can chat")
        raise error(403, "email_not_confirmed", "Confirm your e-mail address first: open the link e-mailed to it. "
                                                "Until then you cannot chat - Edit profile sends a new link")

    def chatting_session(session: Session = Depends(current_session)) -> Session:
        confirm_first(session.user_id)
        return session

    def chatting_user(session: Session = Depends(chatting_session)) -> str:
        return session.user_id

    async def push_waiting(user_id: str, before: bool) -> None:
        """Tells the ID's devices when chatting became possible, or stopped
        being so: it was waiting for the address `before`, or not."""
        waits = waits_for_email(user_id)
        if waits != before:
            await hub.send(user_id, {"type": "profile.update", "waits_for_email": waits})

    async def email_confirmed(user_id: str) -> None:
        """A link e-mailed to the ID's address was used: the address is the
        owner's."""
        waited = waits_for_email(user_id)
        store.mark_verified(user_id, "email")
        await push_waiting(user_id, waited)

    def deleted(user_id: str) -> HTTPException:
        """What a device of a deleted ID is told, with what the ID's key
        signed for it: the device checks that before it forgets the ID."""
        gone = store.deletion(user_id)
        return HTTPException(status_code=410, detail={
            "error": "id_deleted", "error_description": "This ChatCube ID was deleted",
            "deletion": {"user_id": user_id, "at": gone["deleted_at"], "nonce": gone["nonce"],
                         "signature": gone["signature"]}})

    def no_such_user(user_id: str, otherwise: str = "No such user") -> HTTPException:
        """404 for an ID that is not here - said as it is when it was deleted."""
        return error(404, "unknown_user", "This ChatCube ID was deleted" if store.deletion(user_id) else otherwise)

    async def push_devices(user_id: str, state) -> None:
        """Tells the owner's devices, and whoever seals for the ID, that its
        list of devices - or which of them are skipped - changed."""
        frame = {"type": "devices.update", "user_id": user_id, "seq": state.seq, "skip": store.logged_out(user_id)}
        for watcher in {user_id, *store.watchers(user_id)}:
            await hub.send(watcher, frame)

    def is_main(session: Session) -> bool:
        """Whether the request comes from the ID's main device."""
        return store.device_state(session.user_id).main == session.device

    async def push_presence(user_id: str, online: bool, last_seen: int = 0) -> None:
        frame = {"type": "presence", "from": user_id, "status": "online" if online else "offline"}
        if not online and last_seen:
            frame["last_seen"] = last_seen
        for watcher in store.watchers(user_id):
            await hub.send(watcher, frame)

    # So many of a group's last log entries go with its record.
    LOG_TAIL = 5

    def group_record(group) -> dict[str, Any]:
        return group_json(group, store.group_log(group.group_id, max(0, group.log_seq - LOG_TAIL)))

    async def push_group(group) -> None:
        frame = {"type": "group.update", "group": group_record(group)}
        for member in group.members:
            await hub.send(member, frame)

    # ---- service -------------------------------------------------------------

    @app.get("/healthz")
    async def healthz():
        # Whether calls get a STUN and a TURN server (no address, no secret):
        # between two networks a call needs TURN, and this is where to see it.
        # And which database it runs on, for whoever moves it (README).
        return {"status": "ok", "version": __version__, "database": store.kind,
                "calls": {"stun": bool(settings.stun_urls),
                          "turn": bool(settings.turn_urls and settings.turn_secret)}}

    # ---- accounts ------------------------------------------------------------

    def work_for_an_id(user_id: str, body: RegisterBody, client: str) -> None:
        """What a new ID costs the computer that asks for it (shield.py,
        README: "UltraShield"): nothing for a network's first few in an hour,
        then a puzzle that doubles as the network's IDs do, and at
        register_most_per_hour no more at all. Raises when the request does
        not carry what it takes."""
        if settings.register_puzzle == "off":
            return
        network = "id-from:" + shield.network_of(client)
        made = store.count_sends(network, HOUR)
        if made >= settings.register_most_per_hour:
            raise error(429, "too_many_ids", "Too many ChatCube IDs were made from this network - try again in an hour")
        if body.puzzle is not None:
            # Solved: one this relay made, for this ID, as hard as it was
            # when it was handed out.
            why = puzzles.solved(body.puzzle.challenge, body.puzzle.nonce, user_id)
            if not why:
                return
        else:
            why = ""
        # How hard: by the IDs made for the network and by the puzzles handed
        # to it, whichever is more - or a thousand puzzles asked for while
        # they are cheap would buy a thousand IDs at that price.
        asked = max(made, store.count_sends("puzzle-for:" + network, HOUR))
        bits = shield.bits_wanted(asked, store.count_sends("id", HOUR), settings.register_free_per_hour,
                                  settings.register_free_per_hour_total, settings.puzzle_bits,
                                  settings.puzzle_max_bits)
        if settings.register_puzzle == "always":
            bits = max(bits, settings.puzzle_bits)
        if bits == 0:
            return
        store.note_send("puzzle-for:" + network)
        raise HTTPException(status_code=428, detail={
            "error": "puzzle_required",
            "error_description": (f"The puzzle was not solved ({why}) - ChatCube asks again by itself" if why else
                                  "This relay makes an ID from here only for a ChatCube that solves its puzzle "
                                  "first - update ChatCube, or try again in an hour"),
            "puzzle": puzzles.puzzle(user_id, bits)})

    @app.post("/v1/register")
    async def register(body: RegisterBody, request: Request):
        public_key = decode_b64(body.public_key)
        signature = decode_b64(body.signature)
        if not public_key or len(public_key) != 32 or not signature:
            raise error(400, "invalid_request", "public_key and signature must be base64")
        if not verify(public_key, register_message(body.public_key, body.display_name), signature):
            raise error(400, "invalid_signature", "The signature does not prove the key")
        user_id = user_id_for(public_key)
        # A deleted ID stays deleted: no device of it brings it back.
        if store.deletion(user_id):
            raise deleted(user_id)
        if not store.get_user(user_id):
            # A new ID costs nothing to ask for, so it costs something to get.
            client = request.client.host if request.client else "?"
            work_for_an_id(user_id, body, client)
            if store.add_user(user_id, public_key, body.display_name):
                store.note_send("id-from:" + shield.network_of(client))
                store.note_send("id")
                return {"user_id": user_id}
        if not store.add_user(user_id, public_key, body.display_name):
            existing = store.get_user(user_id)
            if not existing or existing.public_key != public_key:
                raise error(409, "conflict", "User id already taken")
        return {"user_id": user_id}

    @app.post("/v1/login/challenge")
    async def login_challenge(body: ChallengeBody):
        if not store.get_user(body.user_id):
            if store.deletion(body.user_id):
                raise deleted(body.user_id)
            raise error(404, "unknown_user", "No such user")
        return {"nonce": challenges.new(body.user_id), "expires_in": settings.challenge_ttl_seconds}

    @app.post("/v1/login")
    async def login(body: LoginBody):
        entry = challenges.pop(body.nonce, None)       # a nonce is good for one attempt
        if not entry or entry[0] != body.user_id or entry[1] < time.time():
            raise error(401, "invalid_challenge", "Unknown or expired challenge")
        user = store.get_user(body.user_id)
        if not user:
            raise error(401, "invalid_signature", "The signature does not match the key")
        # A device signs in, with its own key - not the ID with the ID's
        # (relay 1.11). A ChatCube from before devices names none.
        if not body.device:
            raise error(426, "upgrade_required", "This relay needs a newer ChatCube - update it to sign in")
        state = store.device_state(user.user_id)
        key = decode_b64(state.devices.get(body.device, ""))
        signature = decode_b64(body.signature)
        if not key:
            # A device that was on the list and is not any more - taken out,
            # or replaced as the main device - is told so, with the list that
            # says it: once it has shown that it is that device.
            gone = decode_b64(store.removed_device_key(user.user_id, body.device) or "")
            if gone and signature and verify(gone, login_message(body.nonce, body.device), signature):
                raise HTTPException(status_code=403, detail={
                    "error": "device_removed",
                    "error_description": "This device was taken off the ID's list of devices",
                    "devices": devices_json(user, state)})
            raise error(403, "unknown_device", "This device is not on the ID's list of devices")
        if not signature or not verify(key, login_message(body.nonce, body.device), signature):
            raise error(401, "invalid_signature", "The signature does not match the device's key")
        if body.device in store.logged_out(user.user_id):
            raise error(403, "logged_out", "This device was logged out from another device of the ID")
        why = store.suspension(user.user_id)
        if why is not None:
            raise HTTPException(status_code=403, detail={
                "error": "id_blocked", "error_description": blocked_text(why), "reason": why})
        token = secrets.token_urlsafe(32)
        expires = store.add_session(token, user.user_id, body.device, settings.token_ttl_seconds)
        # Once a client of this user asks, it stays so: an older one on another
        # computer does not open the door again.
        if body.requests:
            store.set_uses_requests(user.user_id, True)
        # "requests": this relay knows contact requests, blocks and signed
        # groups (1.8) - a client that finds it does things that way.
        # "devices": it keeps the list of an ID's devices (1.10).
        # "device_entries": a group's entry may be signed by a device (1.14).
        # "own_signals": signalling between the ID's own devices is passed on (1.15).
        # "keeps_seconds": how long a message waits here for a device that is
        # away (1.15) - one that was away for longer asks the ID's other
        # devices for what it missed.
        # "terms": the version of the terms the owner accepted, "" for none;
        # "delete_id", "reports": the relay deletes an ID, and takes reports (1.18).
        # "waits_for_email": the ID cannot chat until its e-mail address is
        # confirmed (1.20).
        return {"token": token, "expires_at": expires, "user_id": user.user_id, "device": body.device,
                "display_name": user.display_name, "requests": True, "devices": True, "device_entries": True,
                "own_signals": True, "keeps_seconds": settings.queue_ttl_seconds,
                "terms": store.accepted_terms(user.user_id), "delete_id": True, "reports": True,
                "waits_for_email": waits_for_email(user.user_id)}

    @app.post("/v1/logout")
    async def logout(authorization: str = Header(default=""), user_id: str = Depends(current_user)):
        store.remove_session(authorization[7:])
        return {"status": "ok", "user_id": user_id}

    def blocked_text(why: str) -> str:
        """What the owner of a blocked ID reads when they sign in."""
        text = "This ChatCube ID was blocked by the operator of the relay"
        if why:
            text += ": " + why
        if text[-1] not in ".!?":
            text += "."
        if settings.support_address:
            text += f" If you think that is wrong, write to {settings.support_address}."
        return text

    # ---- the terms of service (1.18.0) ----------------------------------------
    # ChatCube shows them, with the house rules, before an ID is made, and
    # again when they change; that the owner accepted a version, and when, is
    # kept here. An older version never takes the place of a newer one: a
    # ChatCube that was not updated asks with the version it knows.

    @app.put("/v1/terms")
    async def accept_terms(body: TermsBody, user_id: str = Depends(current_user)):
        if version_key(body.version) > version_key(store.accepted_terms(user_id)):
            store.accept_terms(user_id, body.version)
        return {"terms": store.accepted_terms(user_id)}

    # ---- the owner's e-mail and phone; account recovery ---------------------
    #
    # The e-mail address is confirmed by a link the relay e-mails to it - at
    # registration (ChatCube sends the address right after its first sign-in)
    # and whenever it changes; the phone number by a code sent by SMS. The
    # owner is told when either could not be sent. A user
    # with a confirmed address can turn recovery on: the relay then keeps a
    # copy of their key, encrypted with its recovery key (README: "Account
    # recovery"). On another computer, ChatCube asks for a recovery by that
    # address; the relay e-mails a link to it - only when an ID really has
    # it, answering the same either way - and once the link's page is
    # approved, the asking computer, which polls with a token only it holds,
    # gets the key.
    #
    # A computer may have the key and not be let in all the same: another one
    # is the ID's main device (devices.py), and it is lost. It shows that it
    # has the key, and the owner confirms by the same link - so that takes no
    # recovery copy, and nobody who never gave one is locked out of an ID
    # they hold the key of (1.17.0; README: "With the ID's key"). The answer
    # is the leave to become the main device, never a key.

    def logout_code_offered() -> bool:
        """Whether an owner can have a logout confirmed by an authenticator's
        code: its secret is kept sealed with the recovery key."""
        return recovery_key is not None

    def recovery_offered() -> bool:
        return recovery_key is not None and notifier.can_email

    def send_later(job) -> None:
        # After the answer, on a worker thread: an SMTP server or an SMS
        # gateway takes its time, and how long must not tell anything.
        asyncio.get_running_loop().run_in_executor(None, job)

    def public_base(request: Request) -> str:
        return settings.public_url or str(request.base_url).rstrip("/")

    def used_up(*limits: tuple[str, int, int]) -> str | None:
        """The key of the first (key, how many, in how many seconds) that is
        used up; otherwise None, and each key is counted once."""
        for key, most, seconds in limits:
            if store.count_sends(key, seconds) >= most:
                return key
        for key in dict.fromkeys(key for key, _, _ in limits):
            store.note_send(key)
        return None

    def rate_limited(*limits: tuple[str, int]) -> bool:
        """True when any (key, per hour) is used up; otherwise each is counted."""
        return used_up(*((key, per_hour, HOUR) for key, per_hour in limits)) is not None

    # ---- what an SMS costs ------------------------------------------------------
    #
    # Whoever runs the relay pays for every SMS, and is paid back by nobody:
    # a relay that texts on request is a way to take its operator's money
    # (the number belongs to whoever asks, and its carrier shares what the
    # SMS cost). So a code goes only to an ID whose owner pays for a plan
    # (plans.py), few go to one number and for one account, and all of a
    # day together stop at sms_per_day (README: "Phone numbers and what an
    # SMS costs").

    def phone_codes_offered() -> bool:
        return notifier.can_sms and plan_checker.configured

    def phone_recovery_offered() -> bool:
        return recovery_key is not None and notifier.can_sms

    def paid_plan(user_id: str) -> dict | None:
        """The plan of this ID while it is paid for."""
        plan = store.get_plan(user_id)
        return plan if plan and plan["paid_until"] >= time.time() else None

    def sms_paused() -> bool:
        """Whether the day's SMS are used up. The operator is told once."""
        if store.count_sends("sms", DAY) < settings.sms_per_day:
            return False
        if store.count_sends("sms-paused", DAY) == 0:
            store.note_send("sms-paused")
            log.error("no more SMS for now: %d went out in the last 24 hours (CHATCUBE_RELAY_SMS_PER_DAY)",
                      settings.sms_per_day)
            if settings.operator_email and notifier.can_email:
                to, most = settings.operator_email, settings.sms_per_day
                send_later(lambda: notifier.send_email(
                    to, "ChatCube relay: no more SMS for now",
                    f"The relay has sent {most} SMS in the last 24 hours, which is all it may "
                    "(CHATCUBE_RELAY_SMS_PER_DAY). Until some of them are a day old it sends none: phone numbers "
                    "are not confirmed and no recovery link is texted.\n\nIf that many people really asked, raise "
                    "the number. If not, somebody is making the relay send: its log names the numbers (masked) "
                    "and the SMS gateway's account the countries they are in."))
        return True

    async def went_out(send, ended=None) -> bool:
        """Runs `send`, which hands a link or a code to its server, on a
        worker thread. Whether it went out, which is waited for (send_later
        answers first): who asks is the owner, on a device of theirs, and
        would look for a message that never comes. One that takes longer than
        SEND_WAIT_SECONDS counts as on its way; `ended`, when given, is told
        how it ends all the same."""
        sending = asyncio.get_running_loop().run_in_executor(None, send)
        if ended:
            sending.add_done_callback(lambda done: ended(done.result()))
        await asyncio.wait({sending}, timeout=SEND_WAIT_SECONDS)
        return sending.result() if sending.done() else True

    # The newest link or code on its way, by its owner and channel: how one
    # before it ends says nothing any more.
    confirming: dict[tuple[str, str], object] = {}

    async def confirm_by(user_id: str, channel: str, address: str, send) -> bool:
        """Sends the link or the code that confirms `address`. Whether it went
        out (went_out); how it ends is kept, for the next look at the
        profile."""
        this = confirming[user_id, channel] = object()

        def ended(sent: bool) -> None:
            if confirming.get((user_id, channel)) is this:
                del confirming[user_id, channel]
                store.note_confirmation(user_id, channel, address, sent)

        return await went_out(send, ended)

    def before_that(user_id: str) -> str:
        return "Until then you cannot write to anyone or call with this ID. " if waits_for_email(user_id) else ""

    async def send_confirmation(request: Request, user_id: str, email: str) -> bool:
        """A link that confirms `email` for `user_id`, e-mailed to it. Whether
        it went out (confirm_by)."""
        if not notifier.can_email:
            return False
        if rate_limited((f"confirm:{user_id}", settings.sends_per_hour)):
            raise error(429, "too_many_links", "Too many links were sent - try again in an hour")
        token = secrets.token_urlsafe(32)
        store.put_link(token, "confirm", user_id, email, settings.confirm_link_ttl_seconds)
        link = f"{public_base(request)}/confirm-email?token={token}"
        hours = settings.confirm_link_ttl_seconds // 3600
        until_then = before_that(user_id)
        return await confirm_by(user_id, "email", email, lambda: notifier.send_email(
            email, "ChatCube: confirm your e-mail address",
            "Please confirm that this e-mail address belongs to your ChatCube ID - open this link:\n\n"
            f"{link}\n\nIt works for {hours} hours. {until_then}With the address confirmed, you can turn "
            "on recovery in ChatCube's Edit profile window and get your ID back by e-mail if you lose your "
            "computer.\n\n"
            "If you did not add this address to a ChatCube ID, ignore this message - nothing happens."))

    async def send_phone_code(user_id: str, phone: str) -> bool:
        """A code texted to `phone`, the number `user_id` has now. Whether it
        went out (confirm_by)."""
        if not phone_codes_offered():
            return False
        plan = paid_plan(user_id)
        if not plan:
            raise error(402, "plan_required", "A phone number is confirmed only for a ChatCube ID whose owner has "
                                              "a paid plan")
        if sms_paused():
            raise error(503, "sms_paused", "No SMS can be sent at the moment - try again tomorrow")
        limit_key = f"verify:{user_id}:phone"
        by_account, by_number = "codes-of:" + plan["account"], "codes-to:" + normalize_phone(phone)
        spent = used_up((limit_key, settings.sends_per_hour, HOUR),
                        (by_number, settings.phone_codes_per_number_per_day, DAY),
                        (by_account, settings.phone_codes_per_month, MONTH))
        if spent:
            raise error(429, "too_many_codes",
                        "This month's codes are used up - a new one can be sent when the oldest is thirty days old"
                        if spent == by_account else
                        "Too many codes were sent to this number today - try again tomorrow" if spent == by_number
                        else "Too many codes were sent - try again in an hour")
        store.note_send("sms")
        code = new_code()
        store.put_code(limit_key, code, settings.code_ttl_seconds)
        minutes = settings.code_ttl_seconds // 60
        return await confirm_by(user_id, "phone", phone, lambda: notifier.send_sms(
            normalize_phone(phone),
            f"ChatCube code {code} - confirms this phone number for your ChatCube ID ({minutes} min)."))

    def own_profile(user_id: str, sent: list[str] | None = None) -> dict[str, Any]:
        c = store.get_contacts(user_id)
        by_code = store.has_authenticator(user_id)
        plan = paid_plan(user_id)
        waiting = store.waiting_recovery(user_id)
        return {**user_json(store.get_user(user_id)), "email": c.email, "phone": c.phone,
                "email_verified": c.email_verified, "phone_verified": c.phone_verified,
                "waits_for_email": waits_for_email(user_id),
                "emergency_logout_available": bool(by_code or (notifier.can_email and c.email_verified)),
                "emergency_logout": "code" if by_code else "email",
                "authenticator_available": logout_code_offered(),
                "recovery_available": recovery_offered(), "phone_codes_available": phone_codes_offered(),
                # 1.19.0: a code needs a paid plan, which the relay knows from a
                # pass (PUT /v1/profile/plan); a recovery by the phone that was
                # confirmed and waits to be handed over, for its owner to stop.
                "paid_plan": plan is not None, "paid_until": plan["paid_until"] if plan else 0,
                "phone_recovery_available": phone_recovery_offered(),
                "recovery_waiting": {"confirmed_at": waiting["approved_at"], "release_at": waiting["release_at"]}
                if waiting else None,
                "email_link_failed": c.email_link_failed and not c.email_verified,
                "phone_code_failed": c.phone_code_failed and not c.phone_verified,
                "recovery_enabled": store.get_escrow(user_id) is not None,
                "share_last_seen": store.shares_last_seen(user_id),
                "sent": sent or []}

    @app.get("/v1/profile")
    async def get_profile(user_id: str = Depends(current_user)):
        return own_profile(user_id)

    @app.put("/v1/profile")
    async def set_profile(body: ProfileBody, request: Request, user_id: str = Depends(current_user)):
        if body.display_name is not None:
            store.set_display_name(user_id, body.display_name)
        if body.share_last_seen is not None and store.set_share_last_seen(user_id, body.share_last_seen):
            if not hub.is_online(user_id):
                # Whoever holds a time from before forgets it now, not at
                # their next sign-in. (One who is online shows none.)
                await push_presence(user_id, False)
            elif body.share_last_seen:
                store.note_seen(user_id)
        sent: list[str] = []
        if body.email is not None or body.phone is not None:
            # A changed address gets a confirmation link, a changed number a
            # code - at once, so that both are waited for as long as one.
            waited = waits_for_email(user_id)
            changed = store.set_contacts(user_id, body.email, body.phone)
            await push_waiting(user_id, waited)         # a changed address is to be confirmed again
            if "phone" in changed and not paid_plan(user_id):
                # Kept, and not confirmed: no code without a paid plan. (Not
                # refused: a ChatCube from before 1.19 sends the number with
                # the address, and the address is to be saved.)
                changed.remove("phone")
            went_out = await asyncio.gather(*(
                send_confirmation(request, user_id, body.email or "") if channel == "email"
                else send_phone_code(user_id, body.phone or "") for channel in changed))
            sent = [channel for channel, out in zip(changed, went_out) if out]
        return own_profile(user_id, sent)

    @app.put("/v1/profile/plan")
    async def set_plan(body: PlanBody, user_id: str = Depends(current_user)):
        """The pass the owner's account gave for this ID: from now on, and
        while the plan is paid for, its phone number can be confirmed."""
        if not plan_checker.configured:
            raise error(503, "not_configured", "This relay does not check plans")
        if rate_limited((f"plan:{user_id}", settings.link_joins_per_hour)):
            raise error(429, "too_many_tries", "Too many passes were shown - try again in an hour")
        try:
            plan = await asyncio.get_running_loop().run_in_executor(None, plan_checker.read, body.plan_pass)
        except plans.NotAPass as refused:
            raise error(403, "not_a_pass", str(refused))
        if plan.user_id != user_id:
            raise error(403, "other_id", "The pass is for another ChatCube ID")
        if plan.paid_until < time.time():
            raise error(402, "plan_required", "The plan the pass names has ended")
        # One account stands for one ID's phone number: an SMS is paid for by
        # one plan. The ID it stood for until now keeps its plan no longer,
        # and its number with it - otherwise one plan confirmed a number a
        # month for as many IDs as there are months.
        before = store.plan_holder(plan.account)
        if before and before != user_id:
            if store.get_contacts(before).phone:
                store.set_contacts(before, None, "")
            store.stop_recoveries(before)
        store.put_plan(user_id, plan.account, plan.paid_until)
        return own_profile(user_id)

    @app.post("/v1/profile/verify")
    async def verify_phone(body: VerifyBody, user_id: str = Depends(current_user)):
        if body.channel == "email":
            raise error(400, "use_the_link", "The e-mail address is confirmed by the link e-mailed to it")
        if not store.get_contacts(user_id).phone:
            raise error(404, "not_set", "There is no phone number to confirm")
        if not store.take_code(f"verify:{user_id}:phone", digits_of(body.code), settings.code_attempts):
            raise error(400, "invalid_code", "That is not the code, or it has expired - ask for a new one")
        store.mark_verified(user_id, "phone")
        return own_profile(user_id)

    @app.post("/v1/profile/verify/resend")
    async def resend(body: VerifyBody, request: Request, user_id: str = Depends(current_user)):
        contacts = store.get_contacts(user_id)
        email = body.channel == "email"
        address = contacts.email if email else contacts.phone
        if not address:
            raise error(404, "not_set", "There is no address to confirm")
        if contacts.email_verified if email else contacts.phone_verified:
            return own_profile(user_id)
        if not (notifier.can_email if email else phone_codes_offered()):
            raise error(503, "not_configured", "This relay cannot send to that channel")
        if email and not await send_confirmation(request, user_id, address):
            raise error(503, "not_sent", "The e-mail with the link could not be sent - check the address, "
                                         "or try again later")
        if not email and not await send_phone_code(user_id, address):
            raise error(503, "not_sent", "The SMS with the code could not be sent - check the phone number, "
                                         "or try again later")
        return own_profile(user_id, [body.channel])

    @app.get("/confirm-email", response_class=HTMLResponse)
    async def confirm_email(token: str = ""):
        link = store.find_link(token, "confirm") if token else None
        if link and normalize_email(store.get_contacts(link["user_id"]).email) != normalize_email(link["email"]):
            link = None             # the address changed since: this link is for the old one
        if not link or not store.use_link(token):
            return HTMLResponse(pages.page(
                "This link does not work any more",
                ["It has expired, it was used already, or the address was changed since it was sent.",
                 "In ChatCube, open Edit profile and choose Send again under your e-mail address for a new one."],
                bad=True), status_code=410)
        waited = waits_for_email(link["user_id"])
        await email_confirmed(link["user_id"])
        user = store.get_user(link["user_id"])
        return HTMLResponse(pages.page(
            "Your e-mail address is confirmed",
            [f"{link['email']} now belongs to the ChatCube ID of {user.display_name if user else 'yours'}.",
             *(["You can chat now: ChatCube goes on by itself."] if waited else []),
             "You can close this page. In ChatCube's Edit profile window you can now turn on recovery, "
             "to get your ID back by e-mail if you lose your computer."]))

    @app.put("/v1/recovery/escrow")
    async def put_escrow(body: EscrowBody, user_id: str = Depends(current_user)):
        if not recovery_offered():
            raise error(503, "not_configured", "This relay offers no account recovery")
        if not store.get_contacts(user_id).email_verified:
            raise error(409, "not_verified", "Confirm the e-mail address first")
        secret = decode_b64(body.secret_key)
        user = store.get_user(user_id)
        if not secret or len(secret) != 64 or not user:
            raise error(400, "invalid_request", "secret_key must be the 64-byte key, base64")
        # Only this user's own key: the public half must be theirs.
        public = Ed25519PrivateKey.from_private_bytes(secret[:32]).public_key().public_bytes(
            Encoding.Raw, PublicFormat.Raw)
        if public != user.public_key or secret[32:] != user.public_key:
            raise error(400, "wrong_key", "That is not this account's key")
        nonce = secrets.token_bytes(12)
        store.put_escrow(user_id, nonce, AESGCM(recovery_key).encrypt(nonce, secret, user_id.encode()))
        return own_profile(user_id)

    @app.delete("/v1/recovery/escrow")
    async def remove_escrow(user_id: str = Depends(current_user)):
        store.remove_escrow(user_id)
        return own_profile(user_id)

    async def start_with_the_key(body: RecoveryStartBody, request: Request) -> dict[str, Any]:
        entry = challenges.pop(body.nonce, None)       # good for one attempt, as at a sign-in
        if not entry or entry[0] != body.user_id or entry[1] < time.time():
            raise error(401, "invalid_challenge", "Unknown or expired challenge")
        user = store.get_user(entry[0])
        signature = decode_b64(body.signature)
        if not user or not signature or not verify(user.public_key, recover_message(body.nonce, body.address),
                                                   signature):
            raise error(401, "invalid_signature", "The signature does not match the ID's key")
        # Whoever asks has the ID's key: told why it does not work, unlike
        # somebody who only knows an address.
        user_id = user.user_id
        if not notifier.can_email:
            raise error(503, "not_configured", "This relay offers no account recovery")
        client = request.client.host if request.client else "?"
        if rate_limited(("recover-key:" + user_id, settings.sends_per_hour),
                        ("recover-from:" + client, settings.recovery_starts_per_client)):
            raise error(429, "too_many_links", "Too many recoveries were started - try again in an hour")
        # The address may never have been confirmed (1.20.0): the link goes to
        # the one a device of the ID gave, not to any that is typed here, and
        # whoever opens it there confirms it that way.
        contacts = store.get_contacts(user_id)
        if not contacts.email:
            raise error(409, "not_verified",
                        "This ChatCube ID has no e-mail address, so there is nowhere to send the link. "
                        "Link this device from the ID's main device instead")
        if normalize_email(contacts.email) != normalize_email(body.address):
            raise error(403, "other_address", "That is not the e-mail address of this device's ChatCube ID")
        if not store.get_escrow(user_id):
            until = in_use_until(user_id)
            if until > time.time():
                day = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(until))
                raise error(409, "devices_in_use",
                            "This ChatCube ID had another main device before, which has its key too. So the key is "
                            "not enough while one of the ID's devices is in use. Link this device from the main "
                            f"device instead - or, if that one is lost, ask again when no device of the ID was "
                            f"connected for a while: at the earliest {day}")
        recovery_id = secrets.token_urlsafe(24)
        poll_token = secrets.token_urlsafe(32)
        store.start_recovery(recovery_id, user_id, poll_token, settings.recovery_ttl_seconds, client, by_key=True)
        token = secrets.token_urlsafe(32)
        email = contacts.email
        store.put_link(token, "recover", user_id, email, settings.recovery_ttl_seconds, recovery_id)
        link = f"{public_base(request)}/recover?token={token}"
        minutes = settings.recovery_ttl_seconds // 60
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        if not await went_out(lambda: notifier.send_email(
            email, "ChatCube: make another computer your main device",
            f"Someone - you, we hope - asked at {when} to make another computer the main device of your ChatCube "
            "ID. That computer has the ID's key already. Your main device until now is signed out then; it can be "
            f"linked again.\n\nTo allow it, open this link and confirm:\n\n{link}\n\n"
            f"It works for {minutes} minutes, once. If this was not you, do NOT confirm: somebody has a copy of your "
            "ID, and without the link they cannot use it.")):
            raise error(503, "not_sent", "The e-mail with the link could not be sent - try again later")
        return {"recovery_id": recovery_id, "poll_token": poll_token,
                "expires_in": settings.recovery_ttl_seconds, "by_key": True}

    def in_use_until(user_id: str) -> float:
        """Until when the ID counts as in use, for somebody who shows its key:
        0 for an ID that still has the main device it began with - nobody but
        that device was ever given the key. A main device that was replaced
        has it too, and may be the one that was stolen: then every device the
        owner uses keeps this way closed."""
        if not store.main_was_replaced(user_id):
            return 0
        seen = [time.time() if hub.is_device_online(user_id, d["device"]) else max(d["last_seen"], d["added_at"])
                for d in store.own_devices(user_id)]
        return max(seen, default=0) + settings.key_recovery_quiet_seconds

    def approval_takes_code(recovery: dict[str, Any]) -> bool:
        """Whether the link alone does not approve it: the owner has a logout
        confirmed by an authenticator, because their mailbox is open on their
        devices - so it says no more here. (With a recovery copy the mailbox
        is enough: that is what turning recovery on means.)"""
        return bool(recovery["by_key"] and not store.get_escrow(recovery["user_id"]) and
                    store.has_authenticator(recovery["user_id"]))

    @app.post("/v1/recovery/start")
    async def recovery_start(body: RecoveryStartBody, request: Request):
        if body.user_id is not None:
            return await start_with_the_key(body, request)
        if "@" not in body.address:
            return start_by_phone(body, request)
        if not recovery_offered():
            raise error(503, "not_configured", "This relay offers no account recovery")
        address = normalize_email(body.address)
        client = request.client.host if request.client else "?"
        if rate_limited(("recover:" + address, settings.sends_per_hour),
                        ("recover-from:" + client, settings.recovery_starts_per_client)):
            raise error(429, "too_many_links", "Too many recoveries were started - try again in an hour")
        # The same answer whether the address belongs to anyone: a recovery
        # is recorded either way; only one for an ID with that address and
        # recovery on gets a link. An ID that confirmed the address comes
        # first - whoever gave it to theirs without confirming it takes
        # nothing from the owner. Without one, an ID that never confirmed it
        # is written to as well (1.20.0): opening the link proves as much as
        # a confirmation does.
        user_id = store.find_verified(address) if "@" in address else None
        confirmed = user_id is not None
        if not confirmed and "@" in address:
            user_id = store.find_unconfirmed(address)
        if user_id and not store.get_escrow(user_id):
            if not confirmed:
                explain_no_recovery(request, user_id)
            user_id = None
        recovery_id = secrets.token_urlsafe(24)
        poll_token = secrets.token_urlsafe(32)
        store.start_recovery(recovery_id, user_id, poll_token, settings.recovery_ttl_seconds, client)
        if user_id:
            token = secrets.token_urlsafe(32)
            email = store.get_contacts(user_id).email
            store.put_link(token, "recover", user_id, email, settings.recovery_ttl_seconds, recovery_id)
            link = f"{public_base(request)}/recover?token={token}"
            minutes = settings.recovery_ttl_seconds // 60
            when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
            whose = "" if confirmed else (
                f"This is the ID {named(user_id)}. This address was given for it and not confirmed yet; confirming "
                "the recovery confirms it too. If you do not know this ID, do not open the link.\n\n")
            send_later(lambda: notifier.send_email(
                email, "ChatCube: recover your ChatCube ID",
                f"Someone - you, we hope - asked at {when} to recover your ChatCube ID on another computer.\n\n{whose}"
                f"To let that computer sign in as you, open this link and confirm:\n\n{link}\n\n"
                f"It works for {minutes} minutes, once. If this was not you, ignore this message: without "
                "the link nobody gets your ID - and you can turn recovery off in ChatCube's Edit profile."))
        return {"recovery_id": recovery_id, "poll_token": poll_token,
                "expires_in": settings.recovery_ttl_seconds}

    def named(user_id: str) -> str:
        user = store.get_user(user_id)
        return f'"{user.display_name}" ({user_id})' if user else user_id

    def explain_no_recovery(request: Request, user_id: str) -> None:
        """Somebody asked for the ID by an address it never confirmed, and it
        keeps no recovery copy: there is no key to hand out. Its owner would
        wait for an e-mail that never comes - told so, with the link that
        confirms the address. (The limits of the request itself count, not
        the owner's own: whoever knows the address uses up none of those.)"""
        email = store.get_contacts(user_id).email
        token = secrets.token_urlsafe(32)
        store.put_link(token, "confirm", user_id, email, settings.confirm_link_ttl_seconds)
        link = f"{public_base(request)}/confirm-email?token={token}"
        hours = settings.confirm_link_ttl_seconds // 3600
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        this, until_then = named(user_id), before_that(user_id)
        send_later(lambda: notifier.send_email(
            email, "ChatCube: your ID, and your e-mail address to confirm",
            f"Someone - you, we hope - asked at {when} to recover the ChatCube ID of this address on another "
            f"computer. The ID is {this}.\n\n"
            "It cannot be brought to another computer by e-mail: recovery is not turned on for it, so this service "
            "has no copy of its key. It is still on the computer or phone it was made on. There you can link other "
            "devices to it (Settings > Networks > Devices).\n\n"
            f"This address was not confirmed yet. {until_then}To confirm it, open this link:\n\n{link}\n\n"
            f"It works for {hours} hours. Then you can also turn on recovery in ChatCube's Edit profile window.\n\n"
            "If you do not know this ID, ignore this message - nothing happens."))

    def start_by_phone(body: RecoveryStartBody, request: Request) -> dict[str, Any]:
        """A recovery by the ID's confirmed phone number, for an owner who
        cannot read the e-mail address any more: the link goes by SMS. What
        it gives is the same; when is not - see approve_by_phone."""
        if not phone_recovery_offered():
            raise error(503, "not_configured", "This relay offers no account recovery by phone")
        number = normalize_phone(body.address)
        if not PHONE_PATTERN.fullmatch(body.address.strip()) or not 7 <= len(number) - 1 <= 15:
            raise error(400, "invalid_request", "address must be an e-mail address, or a phone number in "
                                                "international form (+ and the digits)")
        client = request.client.host if request.client else "?"
        # Before anything is looked up: the answer is the same whether or
        # not the number is anyone's.
        if sms_paused():
            raise error(503, "sms_paused", "No SMS can be sent at the moment - try again tomorrow")
        texts = "recover-texts:" + number
        if used_up(("recover:" + number, settings.sends_per_hour, HOUR),
                   ("recover-from:" + client, settings.recovery_starts_per_client, HOUR),
                   (texts, settings.recovery_texts_per_day, DAY),
                   (texts, settings.recovery_texts_per_month, MONTH)):
            raise error(429, "too_many_links", "Too many recoveries were started for this number - try again "
                                               "tomorrow")
        user_id = store.find_verified(number)
        if user_id and not store.get_escrow(user_id):
            user_id = None
        recovery_id = secrets.token_urlsafe(24)
        poll_token = secrets.token_urlsafe(32)
        store.start_recovery(recovery_id, user_id, poll_token, settings.recovery_ttl_seconds, client,
                             channel="phone")
        if user_id:
            store.note_send("sms")
            # Short: with the address it has to fit one SMS (160 characters),
            # and 128 random bits that work for half an hour, once, are enough.
            token = secrets.token_urlsafe(16)
            store.put_link(token, "recover", user_id, number, settings.recovery_ttl_seconds, recovery_id)
            link = f"{public_base(request)}/recover?token={token}"
            minutes = settings.recovery_ttl_seconds // 60
            send_later(lambda: notifier.send_sms(
                number, f"ChatCube: to recover your ChatCube ID open {link} within {minutes} min. "
                        "Not you? Do nothing."))
        return {"recovery_id": recovery_id, "poll_token": poll_token,
                "expires_in": settings.recovery_ttl_seconds, "by_phone": True,
                "wait": settings.phone_recovery_wait_seconds}

    def still_theirs(link: dict[str, Any]) -> bool:
        """Whether where the link was sent - an address, or a number it was
        texted to - is still the ID's."""
        contacts = store.get_contacts(link["user_id"])
        if "@" in link["email"]:
            return normalize_email(contacts.email) == normalize_email(link["email"])
        return contacts.phone_verified and normalize_phone(contacts.phone) == link["email"]

    def recover_link_page(token: str):
        link = store.find_link(token, "recover") if token else None
        recovery = store.get_recovery(link["recovery_id"]) if link else None
        if link and not still_theirs(link):
            link = None             # the address, or the number, changed since: this link went to the old one
        if not link or not recovery or recovery["expires_at"] < time.time() or recovery["cancelled_at"]:
            return None, HTMLResponse(pages.page(
                "This link does not work any more",
                ["It has expired, it was used already, or the ID's address or number was changed since. Start the "
                 "recovery again in ChatCube (Recover my ChatCube ID, under the sign-in card) for a new one."],
                bad=True), status_code=410)
        return (link, recovery), None

    @app.get("/recover", response_class=HTMLResponse)
    async def recover_page(token: str = ""):
        # Opening the link only asks: a mail scanner opening it approves nothing.
        found, refused = recover_link_page(token)
        if refused:
            return refused
        link, recovery = found
        user = store.get_user(link["user_id"])
        return HTMLResponse(ask_approval(token, user, recovery))

    def ask_approval(token: str, user, recovery: dict[str, Any], refused: str = "") -> str:
        """The page that asks. `refused`: why the last try did not do."""
        asked = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(recovery["expires_at"] - settings.recovery_ttl_seconds))
        if recovery["by_key"]:
            return pages.page(
                "Make that computer your main device?",
                [*([refused] if refused else []),
                 f"A computer that has the key of {user.display_name if user else 'your'}'s ChatCube ID asked at "
                 f"{asked} to become its main device.",
                 "If that was you, confirm below - ChatCube on that computer continues by itself, and the main "
                 "device until now is signed out. If it was not you, close this page: nothing happens without "
                 "this confirmation."],
                bad=bool(refused),
                form=pages.approve_form(token, label="Yes - make that computer my main device",
                                        ask_code=approval_takes_code(recovery)))
        if recovery["channel"] == "phone" and settings.phone_recovery_wait_seconds > 0:
            return pages.page(
                "Recover your ChatCube ID?",
                [f"A computer asked at {asked} to sign in as the ChatCube ID of "
                 f"{user.display_name if user else 'yours'}.",
                 f"If that was you, confirm below. Because this link came by SMS, that computer gets the ID "
                 f"{how_long(settings.phone_recovery_wait_seconds)} after you confirm, not at once: until then "
                 "every device signed in to the ID and its e-mail address are told, and each of them can stop it.",
                 "If it was not you, close this page: nothing happens without this confirmation."],
                form=pages.approve_form(token))
        return pages.page(
            "Recover your ChatCube ID?",
            [f"A computer asked at {asked} to sign in as the ChatCube ID of "
             f"{user.display_name if user else 'yours'}.",
             "If that was you, confirm below - ChatCube on that computer continues by itself. "
             "If it was not you, close this page: nothing happens without this confirmation."],
            form=pages.approve_form(token))

    def how_long(seconds: int) -> str:
        """"24 hours", "30 minutes"."""
        if seconds >= HOUR and seconds % HOUR == 0:
            return "1 hour" if seconds == HOUR else f"{seconds // HOUR} hours"
        minutes = max(1, round(seconds / 60))
        return "1 minute" if minutes == 1 else f"{minutes} minutes"

    async def approve_by_phone(request: Request, token: str, recovery: dict[str, Any]) -> HTMLResponse | None:
        """The link texted to the phone was confirmed. The number alone is
        less than the owner: a carrier hands it to whoever asks well enough
        (a SIM swap), or to its next customer. So the ID is handed over a
        day later, and meanwhile everything else the owner has is told and
        can stop it - every device signed in to the ID, and its e-mail
        address. None when the link was used already."""
        wait, user_id = settings.phone_recovery_wait_seconds, recovery["user_id"]
        if not store.use_link(token) or not store.approve_recovery(
                recovery["recovery_id"], wait, settings.phone_recovery_fetch_seconds):
            return None
        if wait <= 0:
            return HTMLResponse(pages.page(
                "Your ChatCube ID is on its way",
                ["Go back to the computer that asked: ChatCube signs in there by itself in a few seconds.",
                 "You can close this page."]))
        release_at = int(time.time()) + wait
        day = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(release_at))
        await hub.send(user_id, {"type": "recovery.waiting", "release_at": release_at})
        contacts = store.get_contacts(user_id)
        if contacts.email and notifier.can_email:
            stop = secrets.token_urlsafe(32)
            email = contacts.email
            store.put_link(stop, "stop-recovery", user_id, email, wait, recovery["recovery_id"])
            link = f"{public_base(request)}/stop-recovery?token={stop}"
            send_later(lambda: notifier.send_email(
                email, "ChatCube: your ID is about to be recovered by its phone number",
                "Someone - you, we hope - asked to recover your ChatCube ID on another computer and confirmed it "
                f"by the link we texted to the ID's phone number. That computer gets the ID at {day}.\n\n"
                "If this was you, there is nothing to do.\n\nIf it was not, stop it - somebody else reads the "
                f"SMS of your number:\n\n{link}\n\nEvery device signed in to the ID can stop it too (ChatCube "
                "shows a notice there). Then take the phone number out of your profile, in ChatCube's Edit "
                "profile window."))
        return HTMLResponse(pages.page(
            f"Your ChatCube ID is handed over in {how_long(wait)}",
            [f"The computer that asked gets it at {day}. Leave ChatCube open there, or open it again then: it "
             "signs in by itself.",
             "The wait is there because a phone number can come into other hands. Until then every device "
             "signed in to the ID can stop this, and so can the link we e-mailed to the ID's address.",
             "You can close this page."]))

    def origin_of(url: str) -> str:
        parts = urllib.parse.urlsplit(url)
        return f"{parts.scheme}://{parts.netloc}".lower() if parts.scheme and parts.netloc else ""

    def from_another_site(request: Request) -> bool:
        """A form sent by a page that is not the relay's own. Browsers say
        where a POST comes from (Origin; Sec-Fetch-Site in newer ones), and
        no page can make them say it is ours; a request without them is not
        from a browser, so it is not a forged one either."""
        if request.headers.get("sec-fetch-site", "same-origin") not in ("same-origin", "none"):
            return True
        origin = request.headers.get("origin")
        if origin is None:
            return False
        ours = {origin_of(str(request.base_url))}
        if settings.public_url:
            ours.add(origin_of(settings.public_url))
        return origin.strip().lower() not in ours           # "null" included

    @app.post("/recover", response_class=HTMLResponse)
    async def recover_approve(request: Request):
        if from_another_site(request):
            return HTMLResponse(pages.page(
                "Not approved",
                ["The confirmation did not come from the page the e-mailed link opens. Open the link "
                 "again and press the button there."], bad=True), status_code=403)
        form = urllib.parse.parse_qs((await request.body()).decode("utf-8", "replace"))
        token = (form.get("token") or [""])[0]
        found, refused = recover_link_page(token)
        if refused:
            return refused
        link, recovery = found
        if recovery["channel"] == "phone":
            return await approve_by_phone(request, token, recovery) or HTMLResponse(pages.page(
                "This link does not work any more", ["It was used already."], bad=True), status_code=410)
        if approval_takes_code(recovery):
            try:
                confirm_by_code(recovery["user_id"], "recovery", (form.get("code") or [""])[0])
            except HTTPException as wrong:
                return HTMLResponse(ask_approval(token, store.get_user(recovery["user_id"]), recovery,
                                                 wrong.detail["error_description"] + "."), status_code=403)
        if not store.use_link(token) or not store.approve_recovery(recovery["recovery_id"]):
            return HTMLResponse(pages.page("This link does not work any more",
                                           ["It was used already."], bad=True), status_code=410)
        # The link was opened in the address's mailbox: that confirms it.
        await email_confirmed(recovery["user_id"])
        return HTMLResponse(pages.page(
            "Your main device is changing" if recovery["by_key"] else "Your ChatCube ID is on its way",
            ["Go back to the computer that asked: ChatCube signs in there by itself in a few seconds.",
             "You will get an e-mail when it has. You can close this page."]))

    @app.post("/v1/recovery/poll")
    async def recovery_poll(body: RecoveryPollBody):
        """Pending (202) until the link's page is approved; then the key, once
        - or, for a computer that has it, the leave to be the main device."""
        recovery = store.get_recovery(body.recovery_id)
        by_phone = bool(recovery and recovery["channel"] == "phone")
        if not (recovery_offered() or (recovery and recovery["by_key"]) or (by_phone and recovery_key is not None)):
            raise error(503, "not_configured", "This relay offers no account recovery")
        if (not recovery or recovery["expires_at"] < time.time() or
                not hmac.compare_digest(recovery["poll_digest"], hash_token(body.poll_token))):
            raise error(410, "expired", "This recovery has expired - start again")
        if recovery["cancelled_at"]:
            raise error(410, "stopped", "This recovery was stopped by the owner of the ChatCube ID")
        expires_in = int(recovery["expires_at"] - time.time())
        if recovery["approved_at"] is None or not recovery["user_id"]:
            return JSONResponse(status_code=202, content={"status": "pending", "expires_in": expires_in})
        if recovery["release_at"] and recovery["release_at"] > time.time():
            # Confirmed by the link texted to the phone: handed over later,
            # so that the owner's devices and mailbox can stop it (1.19.0).
            return JSONResponse(status_code=202, content={
                "status": "waiting", "release_in": int(recovery["release_at"] - time.time()) + 1,
                "expires_in": expires_in})
        user_id = recovery["user_id"]
        store.end_recovery(body.recovery_id)
        user = store.get_user(user_id)
        if recovery["by_key"] and user:
            contacts = store.get_contacts(user_id)
            when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
            email = contacts.email
            send_later(lambda: notifier.send_email(
                email, "ChatCube: your ID has a new main device",
                f"Another computer became the main device of your ChatCube ID at {when}, through the link e-mailed "
                "to you. The main device until now is signed out.\n\nIf this was you, there is nothing to do. If it "
                "was not, someone has your e-mail and a copy of your ID: secure your e-mail, and make a new "
                "ChatCube ID - its key cannot be taken back."))
            return {**leave_to_be_main(user, contacts), "by_key": True}
        sealed = store.get_escrow(user_id)
        if not sealed or not user:
            raise error(410, "expired", "Recovery was turned off for this ID")
        try:
            secret = AESGCM(recovery_key).decrypt(sealed[0], sealed[1], user_id.encode())
        except InvalidTag:
            raise error(500, "escrow_unreadable", "The recovery copy cannot be read with this relay's key")
        contacts = store.get_contacts(user_id)
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        email = contacts.email
        if by_phone:
            await hub.send(user_id, {"type": "recovery.done"})
            if email and notifier.can_email:
                send_later(lambda: notifier.send_email(
                    email, "ChatCube: your ID was recovered on another computer",
                    f"Your ChatCube ID was recovered on another computer at {when}, through the link texted to "
                    "its phone number.\n\nIf this was you, there is nothing to do. If it was not, someone reads "
                    "the SMS of your number: make a new ChatCube ID - a recovered key cannot be taken back."))
        else:
            send_later(lambda: notifier.send_email(
                email, "ChatCube: your ID was recovered on another computer",
                f"Your ChatCube ID was recovered on another computer at {when}, through the link e-mailed to "
                "you.\n\nIf this was you, there is nothing to do. If it was not, someone has your e-mail: "
                "secure it, and make a new ChatCube ID - a recovered key cannot be taken back."))
        return {**leave_to_be_main(user, contacts), "secret_key": base64.b64encode(secret).decode()}

    # A recovery by the phone that waits to be handed over is stopped by
    # whoever is the owner beyond doubt: a device signed in to the ID, or
    # the link e-mailed to its address when the texted one was confirmed.

    async def stop_recovery_of(user_id: str) -> int:
        stopped = store.stop_recoveries(user_id)
        if stopped:
            await hub.send(user_id, {"type": "recovery.stopped"})
        return stopped

    @app.delete("/v1/recovery/waiting")
    async def stop_waiting_recovery(user_id: str = Depends(current_user)):
        await stop_recovery_of(user_id)
        return own_profile(user_id)

    def stop_link_page(token: str):
        link = store.find_link(token, "stop-recovery") if token else None
        if not link:
            return None, HTMLResponse(pages.page(
                "This link does not work any more",
                ["The recovery it was about is over: it was stopped, or the ID was handed over. ChatCube on a "
                 "device signed in to the ID says which."], bad=True), status_code=410)
        return link, None

    @app.get("/stop-recovery", response_class=HTMLResponse)
    async def stop_recovery_page(token: str = ""):
        # Opening the link only asks, as every link's page does.
        link, refused = stop_link_page(token)
        if refused:
            return refused
        return HTMLResponse(pages.page(
            "Stop the recovery of your ChatCube ID?",
            ["A computer is waiting to be handed your ChatCube ID: the link texted to the ID's phone number "
             "was confirmed.",
             "If that was not you, stop it below. If it was you, close this page."],
            form=pages.approve_form(token, action="stop-recovery", label="Stop it - hand my ChatCube ID to nobody")))

    @app.post("/stop-recovery", response_class=HTMLResponse)
    async def stop_recovery_by_link(request: Request):
        if from_another_site(request):
            return HTMLResponse(pages.page(
                "Not stopped",
                ["The request did not come from the page the e-mailed link opens. Open the link again and "
                 "press the button there."], bad=True), status_code=403)
        form = urllib.parse.parse_qs((await request.body()).decode("utf-8", "replace"))
        token = (form.get("token") or [""])[0]
        link, refused = stop_link_page(token)
        if refused:
            return refused
        store.use_link(token)
        await stop_recovery_of(link["user_id"])
        return HTMLResponse(pages.page(
            "Stopped",
            ["Nobody is handed your ChatCube ID.",
             "Whoever confirmed the texted link reads the SMS of your phone number. Take the number out of your "
             "profile, in ChatCube's Edit profile window, and ask your carrier what happened to it.",
             "You can close this page."]))

    def leave_to_be_main(user, contacts) -> dict[str, Any]:
        """What a recovery the owner approved gives. The ID's key alone signs
        nobody in: the computer that has it now writes itself into the ID's
        device list as the main device, and the token - once, for a while -
        is what lets it (POST /v1/devices)."""
        main_token = secrets.token_urlsafe(32)
        store.put_link(main_token, "main", user.user_id, contacts.email, settings.recovery_ttl_seconds)
        return {"user_id": user.user_id, "display_name": user.display_name, "email": contacts.email,
                "phone": contacts.phone, "main_token": main_token,
                "devices": devices_json(user, store.device_state(user.user_id))}

    # ---- deleting an ID (1.18.0; README: "Deleting an ID") -----------------------
    # Two ways. In ChatCube, on the ID's main device: signed with the ID's own
    # key, so that no linked device - one may be stolen - can do it, and with
    # the code of the authenticator for an owner who has one. And without
    # ChatCube, on the page /delete-id: a link e-mailed to the ID's confirmed
    # address, as for a recovery.

    async def delete_now(user_id: str, nonce: str, signature: str, where: str) -> bool:
        """The deletion itself, once the owner confirmed it. False when the ID
        is gone already."""
        contacts, watchers = store.get_contacts(user_id), store.watchers(user_id)
        was_online = hub.is_online(user_id)
        left = store.delete_user(user_id, nonce, signature)
        if left is None:
            return False
        log.info("an ID was deleted %s", where)
        for known in (known for known in list(confirming) if known[0] == user_id):
            del confirming[known]
        for known in (known for known in list(public_posts) if known[0] == user_id):
            del public_posts[known]
        for link_id in [link_id for link_id, p in pairings.items() if p.user_id == user_id]:
            del pairings[link_id]
        await hub.close_user(user_id)
        if was_online:
            for watcher in watchers:
                await hub.send(watcher, {"type": "presence", "from": user_id, "status": "offline"})
        for group_id in left:
            await push_group(store.get_group(group_id))
        if notifier.can_email and contacts.email_verified:
            when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
            send_later(lambda: notifier.send_email(
                contacts.email, "ChatCube: your ID was deleted",
                f"Your ChatCube ID was deleted at {when}, as was asked for {where}. Your name, your addresses, "
                "your contacts, your devices and the messages waiting for you were deleted from the relay. This "
                "cannot be undone; you can make a new ID at any time.\n\n"
                "This is the last message we send to this address."))
        return True

    @app.post("/v1/account/delete")
    async def delete_account(body: DeleteBody, session: Session = Depends(current_session)):
        user_id = session.user_id
        if not is_main(session):
            raise error(403, "not_main", "Only the ID's main device deletes the ID")
        entry = challenges.pop(body.nonce, None)
        if not entry or entry[0] != user_id or entry[1] < time.time():
            raise error(401, "invalid_challenge", "Unknown or expired challenge")
        signature = decode_b64(body.signature)
        if not signature or not verify(store.get_user(user_id).public_key, delete_message(body.nonce, user_id),
                                       signature):
            raise error(403, "invalid_signature", "The signature does not match the ID's key")
        if store.has_authenticator(user_id):
            confirm_by_code(user_id, session.device, body.code)
        await delete_now(user_id, body.nonce, body.signature, "in ChatCube")
        return {"status": "deleted", "user_id": user_id}

    WHAT_IS_DELETED = ("Your name, e-mail address, phone number, contacts, devices and the messages waiting for you "
                       "are deleted from the relay, at once and for good. Messages you sent stay with the people "
                       "who received them.")

    def delete_link(token: str) -> str | None:
        """Whose ID the link deletes, while it does: not used, not expired,
        and sent to the address the ID still has."""
        link = store.find_link(token, "delete") if token else None
        if not link:
            return None
        contacts = store.get_contacts(link["user_id"])
        return link["user_id"] if contacts.email_verified and contacts.email == link["email"] else None

    def spent_delete_link() -> HTMLResponse:
        return HTMLResponse(pages.page(
            "This link does not work any more",
            ["It has expired or was used already. Ask for a new one on the page you began on."],
            bad=True), status_code=410)

    def ask_deletion(token: str, user_id: str, refused: str = "") -> str:
        """The page that asks. `refused`: why the last try did not do."""
        return pages.page(
            f"Delete the ChatCube ID of {store.get_user(user_id).display_name}?",
            [*([refused] if refused else []), WHAT_IS_DELETED,
             "This cannot be undone. If you did not ask for this, close this page: nothing happens without this "
             "confirmation."],
            bad=bool(refused),
            form=pages.approve_form(token, "delete-id", "Delete my ChatCube ID for good",
                                    ask_code=store.has_authenticator(user_id), danger=True))

    @app.get("/delete-id", response_class=HTMLResponse)
    async def delete_page(token: str = ""):
        if token:
            # Opening the link only asks: a mail scanner opening it deletes nothing.
            user_id = delete_link(token)
            return HTMLResponse(ask_deletion(token, user_id)) if user_id else spent_delete_link()
        in_app = ("In ChatCube, on your main device: open Settings, choose Extras, then Delete my ID.")
        if not notifier.can_email:
            return HTMLResponse(pages.page("Delete your ChatCube ID", [in_app, WHAT_IS_DELETED]))
        return HTMLResponse(pages.page(
            "Delete your ChatCube ID",
            [in_app, "Without ChatCube: type the e-mail address you confirmed for your ID. We send a link to it, "
                     "and you confirm there.", WHAT_IS_DELETED], form=pages.ask_deletion_form()))

    @app.post("/delete-id", response_class=HTMLResponse)
    async def delete_confirm(request: Request):
        if from_another_site(request):
            return HTMLResponse(pages.page(
                "Not confirmed",
                ["The confirmation did not come from this relay's own page. Open the page again and press the "
                 "button there."], bad=True), status_code=403)
        form = urllib.parse.parse_qs((await request.body()).decode("utf-8", "replace"))
        token = (form.get("token") or [""])[0]
        if not token:
            return await send_delete_link(request, normalize_email((form.get("email") or [""])[0]))
        user_id = delete_link(token)
        if not user_id:
            return spent_delete_link()
        if store.has_authenticator(user_id):
            try:
                confirm_by_code(user_id, "delete", (form.get("code") or [""])[0])
            except HTTPException as wrong:
                return HTMLResponse(ask_deletion(token, user_id, wrong.detail["error_description"] + "."),
                                    status_code=403)
        if not store.use_link(token) or not await delete_now(user_id, "", "", "through the link e-mailed to you"):
            return spent_delete_link()
        return HTMLResponse(pages.page(
            "Your ChatCube ID is deleted",
            ["Nothing of it is left on the relay but the fact that it was deleted, and the entries it signed in "
             "the member lists of groups that others are still in.",
             "ChatCube on your devices signs in with it no more; you can remove the application, or make a new ID. "
             "You can close this page."]))

    async def send_delete_link(request: Request, address: str) -> HTMLResponse:
        if not notifier.can_email or not EMAIL_PATTERN.fullmatch(address) or len(address) > 254:
            return HTMLResponse(pages.page(
                "That is not an e-mail address", ["Go back and type the address you confirmed for your ID."],
                bad=True), status_code=400)
        client = request.client.host if request.client else "?"
        if rate_limited(("delete:" + address, settings.sends_per_hour),
                        ("delete-from:" + client, settings.recovery_starts_per_client)):
            return HTMLResponse(pages.page("Too many links were sent", ["Try again in an hour."], bad=True),
                                status_code=429)
        user_id = store.find_verified(address)
        if user_id:
            token = secrets.token_urlsafe(32)
            email = store.get_contacts(user_id).email
            store.put_link(token, "delete", user_id, email, settings.recovery_ttl_seconds)
            link = f"{public_base(request)}/delete-id?token={token}"
            minutes = settings.recovery_ttl_seconds // 60
            when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
            send_later(lambda: notifier.send_email(
                email, "ChatCube: delete your ID",
                f"Someone - you, we hope - asked at {when} to delete your ChatCube ID.\n\n"
                f"To delete it for good, open this link and confirm:\n\n{link}\n\n"
                f"It works for {minutes} minutes, once. If this was not you, ignore this message: nothing is "
                "deleted without the link."))
        # The same page whether the address belongs to anyone.
        return HTMLResponse(pages.page(
            "Look at your e-mail",
            ["If a ChatCube ID has this confirmed address, a link is on its way to it. Nothing is deleted before you "
             "open the link and confirm.",
             "No e-mail? The address may not have been confirmed. Then delete the ID in ChatCube, on your main "
             "device." + (f" Or write to {settings.support_address}." if settings.support_address else "")]))

    # ---- reports (1.18.0; reports.py) ---------------------------------------------

    @app.post("/v1/reports", status_code=201)
    async def make_report(body: ReportBody, user_id: str = Depends(current_user)):
        if body.reason not in reports.REASONS:
            raise error(400, "unknown_reason", "A report's reason is one of: " + ", ".join(reports.REASONS))
        note = body.note.strip()
        if body.reason == "other" and not note:
            raise error(400, "note_required", "Say in a few words what is wrong")
        reported, group_id = body.user_id or "", body.group_id or ""
        if not reported and not group_id:
            raise error(400, "invalid_request", "A report is about a user, a group, or both")
        if reported == user_id:
            raise error(400, "invalid_request", "You cannot report yourself")
        if reported and not store.get_user(reported):
            raise no_such_user(reported)
        if group_id:
            # A group the reporter can see: their own, or a public one.
            group = store.get_group(group_id)
            if not group or (user_id not in group.members and not group.public):
                raise error(404, "unknown_group", "No such group")
        if store.count_sends(f"report:{user_id}", DAY) >= settings.reports_per_day:
            raise error(429, "too_many_reports", "You made %d reports today - more tomorrow"
                        % settings.reports_per_day)
        store.note_send(f"report:{user_id}")
        report = Report(reports.new_report_id(), int(time.time()), user_id, reported, group_id, body.reason, note,
                        [m.model_dump() for m in body.messages])
        store.add_report(report)
        log.info("report %s: %s", report.report_id, report.reason)
        if settings.reports_to and notifier.can_email:
            urgent = "URGENT - " if report.reason in reports.URGENT else ""
            # (What it says stays here: e-mail is read on the way.)
            send_later(lambda: notifier.send_email(
                settings.reports_to, f"{urgent}ChatCube report {report.report_id}: {reports.REASONS[report.reason]}",
                f"Somebody reported {'a group' if group_id else 'a user'}: {reports.REASONS[report.reason]}.\n\n"
                f"To read it, on the relay's server: python -m chatcube_relay.moderate show {report.report_id}"))
        return {"report_id": report.report_id}

    @app.get("/v1/users/{other}")
    async def get_user(other: str, user_id: str = Depends(current_user)):
        user = store.get_user(other)
        if not user:
            raise no_such_user(other)
        return user_json(user)

    # ---- the devices of an ID (devices.py) ------------------------------------
    # One ID, several devices: each has a key of its own, and which of them
    # belong to the ID is a list the ID signs. The relay keeps it and hands it
    # out; it checks every entry so that none gets in that the others would
    # refuse, and they check again - the relay cannot add a device.

    def devices_json(user, state: devices.State, since: int = 0) -> dict[str, Any]:
        """A device list as its readers get it: where it stands, and its
        entries after number `since`."""
        return {"user_id": user.user_id, "public_key": base64.b64encode(user.public_key).decode(),
                "seq": state.seq, "head": state.head, "main": state.main,
                "entries": store.device_log(user.user_id, max(0, since)) if state.seq else [],
                # The devices nobody seals for just now: the ones their
                # owner had logged out (the relay's word, not the list's).
                "skip": store.logged_out(user.user_id)}

    def may_read_devices(owner: str, reader: str) -> bool:
        """The owner, whoever the owner let in, and whoever shares a group
        with them. Anybody else learns of the main device alone."""
        return owner == reader or lets_in(owner, reader) or store.share_a_group(owner, reader)

    def own_devices_json(user_id: str, state: devices.State, since: int = 0) -> dict[str, Any]:
        """The list as anybody who may read it gets it, and - for its owner
        alone - what each device is called, since when it is there, and when
        it was last connected."""
        shown = devices_json(store.get_user(user_id), state, since)
        shown["devices"] = [dict(d, online=hub.is_device_online(user_id, d["device"]))
                            for d in store.own_devices(user_id)]
        # Whether one of them can be logged out from another, and what
        # confirms it: the code of the authenticator the owner registered for
        # it, or else a link to the owner's own address (which is said, so
        # that they know where to look).
        contacts = store.get_contacts(user_id)
        by_code = store.has_authenticator(user_id)
        by_mail = bool(notifier.can_email and contacts.email_verified)
        shown["logout_available"] = by_code or by_mail
        shown["logout_by"] = "code" if by_code else "email"
        shown["logout_address"] = contacts.email if by_mail and not by_code else ""
        shown["logout_code_available"] = logout_code_offered()
        return shown

    @app.get("/v1/devices")
    async def get_own_devices(since: int = 0, user_id: str = Depends(current_user)):
        return own_devices_json(user_id, store.device_state(user_id), since)

    @app.put("/v1/devices/{device}")
    async def name_device(device: str, body: DeviceNameBody, session: Session = Depends(current_session)):
        """What the owner calls a device ("Phone"). A device names itself;
        the main device names any. The name is the owner's alone."""
        if device != session.device and not is_main(session):
            raise error(403, "forbidden", "Only the main device names another device")
        name = " ".join(body.name.split())
        if not store.name_device(session.user_id, device, name):
            raise error(404, "unknown_device", "This device is not on the ID's list of devices")
        state = store.device_state(session.user_id)
        await hub.send(session.user_id, {"type": "devices.update", "user_id": session.user_id, "seq": state.seq})
        return own_devices_json(session.user_id, state, state.seq)

    # ---- logging a device out ---------------------------------------------------
    # Taking a device off the list is the main device's to do, and the main
    # device may be at home - or be the one that was stolen. So any device of
    # the ID can have another one logged out here at once: the relay lets it
    # in no more, and says so to whoever seals for the ID. That is the relay's
    # doing, not a signed entry, and it needs more than a device's word - the
    # stolen device is a device too: a link e-mailed to the ID's confirmed
    # address, with a page and a button as recovery has. The main device lets
    # a device back in; what makes a logout final is the list (a `remove`
    # entry, or a new main device).
    #
    # Somebody who steals a device and reads the owner's e-mail has both. An
    # owner whose mailbox is open on every device has a logout confirmed by
    # the code of an authenticator instead (1.14.0): one the ID's main device
    # registers here, so that the relay can check its codes - the secret is
    # kept sealed with the recovery key, as the recovery copy is. With one
    # registered the link is no way around it: a logout takes the code.

    def authenticator_secret(user_id: str) -> bytes:
        kept = store.get_authenticator(user_id)
        if kept is None or recovery_key is None:
            raise error(503, "not_configured",
                        "This relay cannot check the authenticator's code any more - turn the code off on your "
                        "main device (Settings > Networks > Devices)")
        try:
            return AESGCM(recovery_key).decrypt(kept[0], kept[1], b"authenticator:" + user_id.encode())
        except InvalidTag:
            raise error(503, "not_configured",
                        "This relay cannot check the authenticator's code any more - turn the code off on your "
                        "main device (Settings > Networks > Devices)")

    def confirm_by_code(user_id: str, device: str, code: str | None) -> None:
        """Passes when `code` is what the ID's authenticator shows now, and
        was not used before. `device` is the one asking: what it may try in
        an hour is its own, so that a stolen device cannot use up the tries
        of the one that is to log it out."""
        if not code or not code.strip():
            raise error(403, "code_required", "This ChatCube ID confirms it with the code of its authenticator")
        if rate_limited((f"logout:{user_id}:{device}", settings.logouts_per_hour)):
            raise error(429, "too_many_tries", "Too many codes were tried on this device - try again in an hour")
        # A code is good once: the store takes each half minute's a single time.
        step = totp.verify(authenticator_secret(user_id), code, time.time())
        if step is None or not store.take_authenticator_step(user_id, step):
            raise error(403, "wrong_code", "That is not the code the authenticator shows now")

    async def log_out_now(user_id: str, device: str, by: str, confirmed: str) -> bool:
        """The logout itself, once the owner confirmed it: the device is let
        in no more, its connections close, and who has to know is told."""
        what, asked_on = device_label(user_id, device), device_label(user_id, by)
        if not store.log_device_out(user_id, device, by):
            return False
        await hub.close_device(user_id, device)
        await hub.send(user_id, {"type": "device.logged_out", "device": device, "by": by})
        # Whoever seals for the ID is told who is skipped from now on.
        await push_devices(user_id, store.device_state(user_id))
        contacts = store.get_contacts(user_id)
        if notifier.can_email and contacts.email_verified:
            when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
            email = contacts.email
            send_later(lambda: notifier.send_email(
                email, "ChatCube: a device was logged out",
                f"At {when}, {what} was logged out of your ChatCube ID: asked on {asked_on} and confirmed "
                f"{confirmed}.\n\n"
                "If the device is lost, remove it on your main device (Settings > Networks > Devices). If "
                "this was a mistake, your main device lets it back in there."))
        return True

    def logout_link_page(token: str):
        link = store.find_link(token, "logout") if token else None
        try:
            about = json.loads(link["detail"]) if link else {}
        except ValueError:
            about = {}
        if not link or not about.get("device"):
            return None, HTMLResponse(pages.page(
                "This link does not work any more",
                ["It has expired or was used already. Ask again in ChatCube (Settings > Networks > Devices, "
                 "\"Log out now\") for a new one."], bad=True), status_code=410)
        return (link, about), None

    def device_label(user_id: str, device: str) -> str:
        """A device as its owner knows it: by the name they gave it, as their
        main device, or - with neither - by the beginning of its id."""
        name = store.device_name(user_id, device)
        main = store.device_state(user_id).main == device
        if name:
            return f'your main device "{name}"' if main else f'your device "{name}"'
        return "your main device" if main else f"your device {device[:8]}"

    @app.post("/v1/devices/{device}/logout", status_code=202)
    async def ask_device_logout(device: str, request: Request, body: LogoutBody | None = None,
                                session: Session = Depends(current_session)):
        user_id = session.user_id
        if device == session.device:
            raise error(400, "invalid_request", "A device logs another one out, not itself")
        if device not in store.device_state(user_id).devices:
            raise error(404, "unknown_device", "This device is not on the ID's list of devices")
        if store.has_authenticator(user_id):
            # Confirmed here and now, by the code - and by nothing else.
            confirm_by_code(user_id, session.device, body.code if body else None)
            await log_out_now(user_id, device, session.device, "with the code of your authenticator")
            return JSONResponse(status_code=200, content={"status": "done"})
        contacts = store.get_contacts(user_id)
        if not notifier.can_email or not contacts.email_verified:
            raise error(503, "not_configured",
                        "A device is logged out by a link e-mailed to the ID's confirmed address - this ID has "
                        "none, or this relay sends no e-mail")
        # (Per asking device, as the codes are: see confirm_by_code.)
        if rate_limited((f"logout:{user_id}:{session.device}", settings.logouts_per_hour)):
            raise error(429, "too_many_links", "Too many links were sent - try again in an hour")
        token = secrets.token_urlsafe(32)
        store.put_link(token, "logout", user_id, contacts.email, settings.logout_link_ttl_seconds,
                       detail=json.dumps({"device": device, "by": session.device, "at": int(time.time())}))
        link = f"{public_base(request)}/logout-device?token={token}"
        minutes = settings.logout_link_ttl_seconds // 60
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        what, by = device_label(user_id, device), device_label(user_id, session.device)
        email = contacts.email
        if not await went_out(lambda: notifier.send_email(
            email, "ChatCube: log a device out",
            f"Someone - you, we hope - asked at {when}, on {by}, to log {what} out of your ChatCube ID.\n\n"
            f"To log it out, open this link and confirm:\n\n{link}\n\n"
            f"It works for {minutes} minutes, once. If this was not you, ignore this message - and look at "
            "your devices in ChatCube (Settings > Networks > Devices): one of them asked.")):
            raise error(503, "not_sent", "The e-mail with the link could not be sent, so the device is not logged "
                                         "out. Try again later")
        return {"status": "pending", "expires_in": settings.logout_link_ttl_seconds}

    @app.get("/logout-device", response_class=HTMLResponse)
    async def logout_page(token: str = ""):
        # Opening the link only asks: a mail scanner opening it logs nothing out.
        found, refused = logout_link_page(token)
        if refused:
            return refused
        link, about = found
        user_id = link["user_id"]
        asked = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(about.get("at", 0)))
        return HTMLResponse(pages.page(
            "Log this device out?",
            [f"At {asked}, somebody asked on {device_label(user_id, about.get('by', ''))} to log "
             f"{device_label(user_id, about['device'])} out of your ChatCube ID.",
             "Logged out, it is let in no more and is sent nothing, until your main device lets it back in "
             "or removes it. If you did not ask for this, close this page: nothing happens without this "
             "confirmation."],
            form=pages.approve_form(token, "logout-device", "Yes - log this device out")))

    @app.post("/logout-device", response_class=HTMLResponse)
    async def logout_confirm(request: Request):
        if from_another_site(request):
            return HTMLResponse(pages.page(
                "Not confirmed",
                ["The confirmation did not come from the page the e-mailed link opens. Open the link "
                 "again and press the button there."], bad=True), status_code=403)
        form = urllib.parse.parse_qs((await request.body()).decode("utf-8", "replace"))
        token = (form.get("token") or [""])[0]
        found, refused = logout_link_page(token)
        if refused:
            return refused
        link, about = found
        user_id, device, by = link["user_id"], about["device"], about.get("by", "")
        if not store.use_link(token):
            return HTMLResponse(pages.page("This link does not work any more",
                                           ["It was used already."], bad=True), status_code=410)
        what = device_label(user_id, device)
        # (A link from before the owner chose the code confirms nothing.)
        if store.has_authenticator(user_id):
            return HTMLResponse(pages.page(
                "This link does not work any more",
                ["This ChatCube ID confirms a logout with the code of its authenticator now. Ask again in "
                 "ChatCube (Settings > Networks > Devices, \"Log out now\")."], bad=True), status_code=410)
        await log_out_now(user_id, device, by, "through the link e-mailed to you")
        return HTMLResponse(pages.page(
            "The device is logged out",
            [f"{what[0].upper() + what[1:]} is let in no more and is sent nothing from now on.",
             "If it is lost, remove it on your main device, in Settings > Networks > Devices. You can close "
             "this page."]))

    # The main device itself, logged out - by mistake, or by somebody with a
    # linked device and the owner's mailbox: no main device is there to let
    # it back in, so it asks, and comes back with the same confirmation that
    # sent it away. It has no sign-in: it shows that it is that device as it
    # does to sign in, with a challenge it signs.
    @app.post("/v1/devices/back-in", status_code=202)
    async def ask_back_in(body: BackInBody, request: Request):
        entry = challenges.pop(body.nonce, None)
        if not entry or entry[0] != body.user_id or entry[1] < time.time():
            raise error(401, "invalid_challenge", "Unknown or expired challenge")
        user_id, device = body.user_id, body.device or ""
        state = store.device_state(user_id)
        key = decode_b64(state.devices.get(device, ""))
        signature = decode_b64(body.signature)
        if not key or not signature or not verify(key, login_message(body.nonce, device), signature):
            raise error(401, "invalid_signature", "The signature does not match the device's key")
        if device not in store.logged_out(user_id):
            raise error(409, "conflict", "This device is not logged out")
        if state.main != device:
            raise error(403, "not_main", "A linked device is let back in from the ID's main device")
        if store.has_authenticator(user_id):
            # As the logout was confirmed: by the code, here and now.
            confirm_by_code(user_id, device, body.code)
            if store.let_device_in(user_id, device):
                await push_devices(user_id, store.device_state(user_id))
            return JSONResponse(status_code=200, content={"status": "done"})
        contacts = store.get_contacts(user_id)
        if not notifier.can_email or not contacts.email_verified:
            raise error(503, "not_configured", "This relay cannot e-mail the ID's owner")
        if rate_limited((f"logout:{user_id}:{device}", settings.logouts_per_hour)):
            raise error(429, "too_many_links", "Too many links were sent - try again in an hour")
        token = secrets.token_urlsafe(32)
        store.put_link(token, "backin", user_id, contacts.email, settings.logout_link_ttl_seconds,
                       detail=json.dumps({"device": device, "at": int(time.time())}))
        link = f"{public_base(request)}/let-device-in?token={token}"
        minutes = settings.logout_link_ttl_seconds // 60
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        what = device_label(user_id, device)
        email = contacts.email
        if not await went_out(lambda: notifier.send_email(
            email, "ChatCube: let a device back in",
            f"Someone - you, we hope - asked at {when}, on {what}, to let it back into your ChatCube ID. It was "
            f"logged out.\n\nTo let it back in, open this link and confirm:\n\n{link}\n\n"
            f"It works for {minutes} minutes, once. If you logged that device out because it is lost or stolen, "
            "do NOT confirm: whoever has it asked.")):
            raise error(503, "not_sent", "The e-mail with the link could not be sent, so the device is still logged "
                                         "out. Try again later")
        return {"status": "pending", "expires_in": settings.logout_link_ttl_seconds}

    def back_in_link(token: str):
        link = store.find_link(token, "backin") if token else None
        try:
            about = json.loads(link["detail"]) if link else {}
        except ValueError:
            about = {}
        if not link or not about.get("device"):
            return None, HTMLResponse(pages.page(
                "This link does not work any more",
                ["It has expired or was used already. Ask again on the device that was logged out."], bad=True),
                status_code=410)
        return (link, about), None

    @app.get("/let-device-in", response_class=HTMLResponse)
    async def back_in_page(token: str = ""):
        found, refused = back_in_link(token)
        if refused:
            return refused
        link, about = found
        return HTMLResponse(pages.page(
            "Let this device back in?",
            [f"Somebody asked on {device_label(link['user_id'], about['device'])} to let it back into your "
             "ChatCube ID. It was logged out.",
             "If you logged it out because it is lost or stolen, close this page: whoever has it asked, and "
             "nothing happens without this confirmation."],
            form=pages.approve_form(token, "let-device-in", "Yes - let this device back in")))

    @app.post("/let-device-in", response_class=HTMLResponse)
    async def back_in_confirm(request: Request):
        if from_another_site(request):
            return HTMLResponse(pages.page(
                "Not confirmed",
                ["The confirmation did not come from the page the e-mailed link opens. Open the link "
                 "again and press the button there."], bad=True), status_code=403)
        form = urllib.parse.parse_qs((await request.body()).decode("utf-8", "replace"))
        token = (form.get("token") or [""])[0]
        found, refused = back_in_link(token)
        if refused:
            return refused
        link, about = found
        user_id, device = link["user_id"], about["device"]
        if not store.use_link(token):
            return HTMLResponse(pages.page("This link does not work any more",
                                           ["It was used already."], bad=True), status_code=410)
        what = device_label(user_id, device)
        if store.has_authenticator(user_id):
            return HTMLResponse(pages.page(
                "This link does not work any more",
                ["This ChatCube ID confirms it with the code of its authenticator now. Ask again on the device "
                 "that was logged out."], bad=True), status_code=410)
        if store.let_device_in(user_id, device):
            await push_devices(user_id, store.device_state(user_id))
        return HTMLResponse(pages.page(
            "The device is let back in",
            [f"{what[0].upper() + what[1:]} signs in again from now on. You can close this page."]))

    @app.delete("/v1/devices/{device}/logout")
    async def let_device_back_in(device: str, session: Session = Depends(current_session)):
        # A mistake is the main device's to undo, as a removal is its to make.
        if not is_main(session):
            raise error(403, "not_main", "A device is let back in from the ID's main device")
        if not store.let_device_in(session.user_id, device):
            raise error(404, "unknown_device", "No such device is logged out")
        state = store.device_state(session.user_id)
        await push_devices(session.user_id, state)
        return own_devices_json(session.user_id, state, state.seq)

    # What confirms a logout is the main device's to choose, as the list of
    # devices is its to change: a linked device that could register an
    # authenticator of its own would need nothing else to log the others out.
    async def authenticator_changed(user_id: str, subject: str, text: str) -> dict[str, Any]:
        state = store.device_state(user_id)
        # Every device of the owner asks again what confirms a logout.
        await hub.send(user_id, {"type": "devices.update", "user_id": user_id, "seq": state.seq})
        contacts = store.get_contacts(user_id)
        if notifier.can_email and contacts.email_verified:
            email = contacts.email
            send_later(lambda: notifier.send_email(email, subject, text))
        return own_devices_json(user_id, state, state.seq)

    @app.put("/v1/profile/authenticator")
    async def set_authenticator(body: AuthenticatorBody, session: Session = Depends(current_session)):
        user_id = session.user_id
        if not logout_code_offered():
            raise error(503, "not_configured", "This relay keeps no authenticator - it has no recovery key")
        if not is_main(session):
            raise error(403, "not_main", "What confirms a logout is chosen on the ID's main device")
        secret = totp.decode_secret(body.secret)
        if secret is None:
            raise error(400, "invalid_request", "secret must be an authenticator's key: Base32, 80 bits or more")
        # The first code shows that the authenticator has the key. (It is
        # not used up: the next logout may come within the same half minute.)
        if totp.verify(secret, body.code, time.time()) is None:
            raise error(403, "wrong_code", "That is not the code the authenticator shows for this key")
        nonce = secrets.token_bytes(12)
        store.put_authenticator(user_id, nonce,
                                AESGCM(recovery_key).encrypt(nonce, secret, b"authenticator:" + user_id.encode()))
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        return await authenticator_changed(
            user_id, "ChatCube: a logout is confirmed by an authenticator's code now",
            f"At {when}, {device_label(user_id, session.device)} registered an authenticator for your ChatCube "
            "ID. From now on, logging one of your devices out is confirmed by the code it shows - no link is "
            "e-mailed for it any more.\n\n"
            "If this was not you, somebody else has your main device: log it out from another of your devices "
            "if you still can, or make a device that keeps a spare key the main one.")

    @app.delete("/v1/profile/authenticator")
    async def remove_authenticator(session: Session = Depends(current_session)):
        user_id = session.user_id
        if not is_main(session):
            raise error(403, "not_main", "What confirms a logout is chosen on the ID's main device")
        if not store.remove_authenticator(user_id):
            raise error(404, "not_found", "No authenticator is registered")
        when = time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())
        return await authenticator_changed(
            user_id, "ChatCube: a logout is confirmed by an e-mailed link again",
            f"At {when}, {device_label(user_id, session.device)} took the authenticator off your ChatCube ID. "
            "From now on, logging one of your devices out is confirmed by a link e-mailed to this address.\n\n"
            "If this was not you, somebody else has your main device: log it out from another of your devices, "
            "or make a device that keeps a spare key the main one.")

    # ---- linking a device ------------------------------------------------------
    # A new device has no ID yet, so it cannot sign in: it opens a pairing
    # here, and the main device of the ID it is to belong to joins it - by the
    # code the new device shows, typed or read from a QR code. The two then
    # agree on a key and talk through here in frames the relay cannot read
    # (the client's DirectLinking.h); whether they are the two they think is
    # theirs to check - by the number both screens show, or the QR code. The
    # relay only makes sure a pairing is short-lived, joined once, and joined
    # by a main device. It is kept in memory: one that a restart loses is
    # started again.

    def open_pairing(link_id: str) -> Pairing:
        now = time.time()
        for known, pairing in list(pairings.items()):
            if pairing.expires < now:
                del pairings[known]
        pairing = pairings.get(link_id)
        if not pairing:
            raise error(404, "unknown_link", "This pairing has ended - start again on the new device")
        return pairing

    def pairing_side(pairing: Pairing, token: str | None, authorization: str) -> bool:
        """Which side asks: True for the new device, False for the main one."""
        if token is not None:
            if not hmac.compare_digest(pairing.token_digest, hash_token(token)):
                raise error(401, "unauthorized", "This is not the device that started the pairing")
            return True
        session = session_of(authorization)
        if not session or (session.user_id, session.device) != (pairing.user_id, pairing.device):
            raise error(401, "unauthorized", "This is not the device that joined the pairing")
        return False

    @app.post("/v1/link")
    async def link_start(request: Request):
        client = request.client.host if request.client else "?"
        if rate_limited(("link-from:" + client, settings.link_starts_per_client)):
            raise error(429, "too_many_links", "Too many devices were linked from here - try again in an hour")
        now = time.time()
        for known, pairing in list(pairings.items()):
            if pairing.expires < now:
                del pairings[known]
        taken = {pairing.code for pairing in pairings.values()}
        code = new_link_code()
        while code in taken:
            code = new_link_code()
        link_id = secrets.token_urlsafe(18)
        token = secrets.token_urlsafe(32)
        pairings[link_id] = Pairing(code, hash_token(token), now + settings.link_ttl_seconds)
        return {"link_id": link_id, "code": code, "token": token, "expires_in": settings.link_ttl_seconds}

    @app.post("/v1/link/join")
    async def link_join(body: LinkJoinBody, session: Session = Depends(current_session)):
        # Only the main device adds a device, so only it joins a pairing.
        if not is_main(session):
            raise error(403, "not_main", "A device is linked from the ID's main device")
        # A code is short: whoever guesses at them is stopped early.
        if rate_limited((f"link-join:{session.user_id}", settings.link_joins_per_hour)):
            raise error(429, "too_many_links", "Too many pairing codes were tried - try again in an hour")
        now = time.time()
        code = link_code_of(body.code or "")
        found = None
        for link_id, pairing in pairings.items():
            if pairing.expires < now:
                continue
            if (body.link_id and hmac.compare_digest(link_id, body.link_id)) or (code and pairing.code == code):
                found = (link_id, pairing)
        if not found:
            raise error(404, "unknown_link", "No device shows this code just now - check it, or start again there")
        link_id, pairing = found
        if pairing.user_id and (pairing.user_id, pairing.device) != (session.user_id, session.device):
            raise error(409, "conflict", "Another device joined this pairing already - start again")
        pairing.user_id, pairing.device = session.user_id, session.device
        return {"link_id": link_id, "expires_in": int(pairing.expires - now)}

    @app.post("/v1/link/{link_id}")
    async def link_frames(link_id: str, body: LinkFrameBody, authorization: str = Header(default="")):
        """One call both ways: `frame` is left for the other side, and what
        the other side left after number `after` is answered."""
        pairing = open_pairing(link_id)
        new_device = pairing_side(pairing, body.token, authorization)
        mine, theirs = (pairing.from_new, pairing.from_main) if new_device else (pairing.from_main, pairing.from_new)
        if body.frame is not None:
            if len(mine) >= LINK_FRAMES:
                raise error(400, "too_many_frames", "This pairing has carried all it may - start again")
            mine.append(body.frame)
        return {"frames": theirs[body.after:], "next": len(theirs), "joined": bool(pairing.user_id),
                "expires_in": max(0, int(pairing.expires - time.time()))}

    @app.post("/v1/link/{link_id}/close")
    async def link_close(link_id: str, body: LinkFrameBody, authorization: str = Header(default="")):
        pairing = pairings.get(link_id)
        if pairing:
            pairing_side(pairing, body.token, authorization)
            del pairings[link_id]
        return {"status": "ok"}

    @app.post("/v1/devices")
    async def post_device_entry(body: DeviceEntryBody, authorization: str = Header(default="")):
        # Who may deliver an entry: a device of the ID that is signed in. With
        # nobody signed in, two entries are taken all the same, because no
        # device could sign in without them - the list's first entry, and a
        # new main device after a recovery the owner approved. The ID's key
        # signed both, which the rules check as for any entry.
        session = session_of(authorization)
        user_id = session.user_id if session else (body.user_id or "")
        user = store.get_user(user_id)
        if not user:
            raise error(401, "unauthorized", "Sign in, or name the ID whose list this begins")
        state = store.device_state(user_id)
        action = str(body.entry.get("action"))
        recovered = None
        if not session and state.seq:
            recovered = store.find_link(body.main_token or "", "main")
            if action != "main" or not recovered or recovered["user_id"] != user_id:
                raise error(401, "unauthorized", "Only a signed-in device of the ID changes its list")
        try:
            entry = devices.clean(body.entry)
            if entry["seq"] != state.seq + 1 or entry["prev"] != state.head:
                raise error(409, "conflict", "The device list has changed; read it and sign again")
            after = devices.apply(user_id, user.public_key, entry, state)
        except devices.NotAllowed as refused:
            reason = str(refused)
            raise error(403, "forbidden", reason[0].upper() + reason[1:]) from None
        except devices.Refused as refused:
            raise error(400, "invalid_entry", "The entry was refused: %s" % refused) from None
        if entry["action"] == "add" and len(after.linked) > settings.max_devices:
            raise error(400, "too_many_devices",
                        "An ID has at most %d devices beside its main one" % settings.max_devices)
        if recovered and not store.use_link(body.main_token or ""):
            raise error(401, "unauthorized", "This recovery has been used")
        store.write_device_entry(user_id, entry, after)
        # Whoever is off the list is out: its sign-ins, what waited for it,
        # its keys for new sessions, its connections.
        for gone in set(state.devices) - set(after.devices):
            store.forget_device(user_id, gone)
            await hub.close_device(user_id, gone)
        await push_devices(user_id, after)
        return devices_json(user, after, state.seq)       # (no names: this answer is not only the owner's)

    @app.get("/v1/users/{other}/devices")
    async def get_devices(other: str, since: int = 0, user_id: str = Depends(current_user)):
        user = store.get_user(other)
        if not user:
            raise error(404, "unknown_user", "No such user")
        state = store.device_state(other)
        if may_read_devices(other, user_id):
            return devices_json(user, state, since)
        # Not let in yet: the main device and its certificate, so that a few
        # words can be left for it - not how many devices there are.
        entry = store.device_entry(other, "main", state.main) if state.main else None
        return {"user_id": user.user_id, "public_key": base64.b64encode(user.public_key).decode(),
                "main": {"device": entry["device"], "key": entry["key"], "cert": entry["cert"]} if entry else None}

    # ---- prekeys -------------------------------------------------------------
    # Whoever writes to someone for the first time - or anew - begins a
    # session with the keys that person left here, so they need not be online
    # (forward secrecy: the client's DirectRatchet.h). The relay checks the
    # signature so that nobody is left with keys that do not work; the client
    # checks it again and need not believe the relay.

    @app.put("/v1/prekeys")
    async def put_prekeys(body: PrekeysBody, session: Session = Depends(current_session)):
        # A device's own: signed with its key, and kept for it.
        key = decode_b64(store.device_state(session.user_id).devices.get(session.device, ""))
        prekeys = body.prekeys.model_dump()
        if not key or not prekeys_hold(key, prekeys):
            raise error(400, "invalid_signature", "These are not keys signed by this device")
        store.set_prekeys(session.user_id, session.device, json.dumps(prekeys))
        return {"status": "ok"}

    @app.post("/v1/prekeys/query")
    async def query_prekeys(body: PrekeysQueryBody, user_id: str = Depends(current_user)):
        """Of those named, the keys of each of their devices that left any.
        Of someone who has not let the caller in, the main device's alone -
        as with the device list."""
        out: dict[str, dict[str, Any]] = {}
        for other, by_device in store.prekeys(body.ids).items():
            if not may_read_devices(other, user_id):
                main = store.device_state(other).main
                by_device = {device: keys for device, keys in by_device.items() if device == main}
            if by_device:
                out[other] = {device: json.loads(keys) for device, keys in by_device.items()}
        return {"prekeys": out}

    # ---- contacts ------------------------------------------------------------
    # Being on someone's list is theirs to decide. Whoever adds a person is
    # put there as a request (accepted: false) until that person adds them
    # too - or at once, for a client that does not know requests yet. Until
    # then: a few messages, no presence, no signalling, no groups.

    def lets_in(owner: str, other: str) -> bool:
        """Whether `other` may reach `owner` beyond writing a first message."""
        if store.has_blocked(owner, other):
            return False
        return store.has_accepted(owner, other) or not store.uses_requests(owner)

    def contact_json(user, owner: str, accepted: bool, accepted_owner: bool) -> dict[str, Any]:
        """`accepted`: the owner of the list let them in; `accepted_you`: they
        let the owner in, who sees then whether they are online, or since when
        they are not."""
        out = user_json(user, hub.is_online(user.user_id)) if accepted_owner else \
            {**user_json(user), "presence": "unknown"}
        return {**out, "accepted": accepted, "accepted_you": accepted_owner}

    @app.get("/v1/contacts")
    async def list_contacts(user_id: str = Depends(current_user)):
        return {"contacts": [contact_json(c.user, user_id, c.accepted, c.accepted_owner)
                             for c in store.contacts(user_id)]}

    @app.put("/v1/contacts/{other}")
    async def add_contact(other: str, user_id: str = Depends(chatting_user)):
        user = store.get_user(other)
        if not user:
            raise no_such_user(other)
        if other == user_id:
            raise error(400, "invalid_request", "You cannot add yourself")
        store.unblock(user_id, other)
        if store.add_contact(user_id, other) and not store.has_blocked(other, user_id):
            # The person added learns who added them: the adder joins their
            # list too - so a ChatCube that is away finds it at its next
            # sign-in (GET /v1/contacts) - and one that is online is told now.
            # Someone who had added the adder before is told they are in.
            adder = store.get_user(user_id)
            if adder:
                accepted = not store.uses_requests(other)
                new = store.add_contact(other, user_id, accepted)
                accepted = store.has_accepted(other, user_id)
                await hub.send(other, {"type": "contact.added" if new else "contact.accepted",
                                       "contact": contact_json(adder, other, accepted, True)})
        return contact_json(user, user_id, True, store.has_accepted(other, user_id))

    @app.delete("/v1/contacts/{other}")
    async def remove_contact(other: str, user_id: str = Depends(current_user)):
        store.remove_contact(user_id, other)
        return {"status": "ok"}

    # Blocking someone: nothing they send gets here, and they are not told.

    @app.get("/v1/blocks")
    async def list_blocks(user_id: str = Depends(current_user)):
        return {"blocked": [user_json(u) for u in store.blocked(user_id)]}

    @app.put("/v1/blocks/{other}")
    async def block_user(other: str, user_id: str = Depends(current_user)):
        if other == user_id:
            raise error(400, "invalid_request", "You cannot block yourself")
        if not store.get_user(other):
            raise error(404, "unknown_user", "No such user")
        watching = other in store.watchers(user_id)
        store.block(user_id, other)
        if watching and hub.is_online(user_id):
            # The last they hear: or they would see the owner online for good.
            await hub.send(other, {"type": "presence", "from": user_id, "status": "offline"})
        return {"status": "ok"}

    @app.delete("/v1/blocks/{other}")
    async def unblock_user(other: str, user_id: str = Depends(current_user)):
        store.unblock(user_id, other)
        return {"status": "ok"}

    # ---- groups --------------------------------------------------------------

    @app.post("/v1/groups")
    async def create_group(body: GroupBody, session: Session = Depends(chatting_session)):
        user_id = session.user_id
        members = [m for m in dict.fromkeys(body.members) if m != user_id]
        if len(members) + 1 > settings.max_group_members:
            raise error(400, "too_many_members", "A group holds at most %d members" % settings.max_group_members)
        for m in members:
            may_bring(user_id, m)
        entry = state = None
        if body.entry is not None:
            entry, state = checked_entry(body.group_id or "", body.entry, roster.State(), user_id, session.device)
            if entry["action"] != "create" or set(state.members) != {user_id, *members}:
                raise error(400, "invalid_entry", "The first entry names the group's members")
            if store.get_group(body.group_id):
                raise error(409, "conflict", "There is a group with this id")
        group = store.create_group(user_id, body.title, members, body.group_id if entry else "")
        if entry:
            store.write_roster(group.group_id, entry, state)
            group = store.get_group(group.group_id)
        await push_group(group)
        return group_record(group)

    @app.get("/v1/groups")
    async def list_groups(user_id: str = Depends(current_user)):
        return {"groups": [group_record(g) for g in store.groups_of(user_id)]}

    def may_bring(user_id: str, member: str) -> None:
        """A group is no way around a contact request: whoever is brought into
        one has accepted the person who brings them."""
        if not store.get_user(member):
            raise error(404, "unknown_user", "No such user: " + member)
        if not lets_in(member, user_id):
            raise error(403, "not_a_contact", "%s has not accepted you as a contact yet" %
                        store.get_user(member).display_name)

    # ---- the signed member list (roster.py) ----------------------------------

    def checked_entry(group_id: str, raw: dict[str, Any], state: roster.State, user_id: str, device: str):
        """The entry and the state after it; 409 when the log has moved on."""
        try:
            entry = roster.clean(raw)
            if entry["actor"] != user_id:
                raise error(403, "forbidden", "An entry is posted by whoever signed it")
            # One a device signed comes from that device, signed in here: a
            # device its ID's list took out, or its owner logged out, is not.
            # (Its certificate would still hold - which is why this is asked.)
            if entry.get("device") and entry["device"] != device:
                raise error(403, "forbidden", "An entry a device signed is posted by that device")
            if entry["seq"] != state.seq + 1 or entry["prev"] != state.head:
                raise error(409, "conflict", "The group has changed; read its log and sign again")
            return entry, roster.apply(group_id, entry, state)
        except roster.NotAllowed as refused:
            reason = str(refused)
            raise error(403, "forbidden", reason[0].upper() + reason[1:]) from None
        except roster.Refused as refused:
            raise error(400, "invalid_entry", "The entry was refused: %s" % refused) from None

    def needs_signature(group) -> None:
        """A change of members without a signature, in a group that has a
        signed list: the others would not believe it."""
        if group.log_seq:
            raise error(409, "signature_required",
                        "This group's members sign who is in it - update ChatCube to change that")

    @app.get("/v1/groups/{group_id}/log")
    async def get_group_log(group_id: str, since: int = 0, user_id: str = Depends(current_user)):
        # For a public group, whoever wants to join reads it first.
        group = store.get_group(group_id)
        if not group or (user_id not in group.members and not group.public):
            raise error(404, "unknown_group", "No such group")
        return {"group": group_json(group), "entries": store.group_log(group_id, max(0, since))}

    @app.post("/v1/groups/{group_id}/log")
    async def post_group_log(group_id: str, body: LogEntryBody, session: Session = Depends(current_session)):
        user_id = session.user_id
        group = store.get_group(group_id)
        action = str(body.entry.get("action"))
        if not group or (user_id not in group.members and not (action == "join" and group.public)):
            raise error(404, "unknown_group", "No such group")
        entry, state = checked_entry(group_id, body.entry, group.roster, user_id, session.device)
        subject = entry["subject"]
        if action in ("add", "join", "public"):
            confirm_first(user_id)
        limit = settings.max_public_group_members if group.public else settings.max_group_members
        if group.state and action in ("add", "join", "public"):
            raise closed_group(group)
        if action == "adopt":
            # The list as it is, not as someone would like it.
            if set(state.members) != set(group.members) or state.owner != group.owner or \
                    state.public != group.public:
                raise error(409, "conflict", "The group has changed; read it and sign again")
        elif action in ("add", "join") and subject not in group.members:
            if len(group.members) >= limit:
                raise error(400, "too_many_members", "The group is full")
            if group.owner != user_id and store.is_banned(group_id, subject):
                raise error(403, "banned", "The group's owner took this person out of the group")
            if action == "add":
                may_bring(user_id, subject)
        store.write_roster(group_id, entry, state)
        updated = store.get_group(group_id)
        await push_group(updated)
        if action in ("remove", "leave") and subject in group.members:
            await hub.send(subject, {"type": "group.update", "group": removed_json(group, updated)})
            if subject == user_id:
                return removed_json(group, updated)
        return group_record(updated)

    def closed_group(group) -> HTTPException:
        """Nobody new comes into it: its owner deleted their ID, or the
        operator closed it - then nothing is sent in it either."""
        if group.state == "unlisted":
            return error(403, "group_closed", "This group takes no new members: its owner deleted their ChatCube ID")
        return error(403, "group_closed", "This group was closed by the operator of the relay"
                     + (": " + group.closed_why if group.closed_why else ""))

    # ---- public groups -------------------------------------------------------
    # A group its owner made public is listed for everyone signed in and
    # joined by anyone who wants to - its messages stay sealed for each
    # member, so the relay still reads none of them.

    @app.get("/v1/public-groups")
    async def list_public_groups(q: str = "", user_id: str = Depends(current_user)):
        mine = {g.group_id for g in store.groups_of(user_id)}
        return {"groups": [{**g, "conversation": GROUP_PREFIX + g["group_id"], "joined": g["group_id"] in mine}
                           for g in store.public_groups(q.strip()[:64])],
                "max_members": settings.max_public_group_members}

    @app.put("/v1/groups/{group_id}/public")
    async def set_group_public(group_id: str, body: PublicBody, user_id: str = Depends(current_user)):
        group = member_group(group_id, user_id)
        if group.owner != user_id:
            raise error(403, "forbidden", "Only the owner makes a group public or private")
        if body.public:
            confirm_first(user_id)
        needs_signature(group)
        if body.public and group.state:
            raise closed_group(group)
        store.set_group_public(group_id, body.public)
        group = store.get_group(group_id)
        await push_group(group)
        return group_record(group)

    @app.post("/v1/groups/{group_id}/join")
    async def join_group(group_id: str, user_id: str = Depends(chatting_user)):
        group = store.get_group(group_id)
        if not group or not group.public:
            raise error(404, "unknown_group", "No such public group")
        if store.is_banned(group_id, user_id):
            raise error(403, "banned", "The group's owner took you out of this group")
        if user_id not in group.members:
            if group.state:
                raise closed_group(group)
            needs_signature(group)
            if len(group.members) >= settings.max_public_group_members:
                raise error(400, "too_many_members", "The group is full")
            store.add_member(group_id, user_id)
            group = store.get_group(group_id)
            await push_group(group)
        return group_record(group)

    def member_group(group_id: str, user_id: str):
        group = store.get_group(group_id)
        if not group or user_id not in group.members:
            raise error(404, "unknown_group", "No such group")
        return group

    @app.get("/v1/groups/{group_id}")
    async def get_group(group_id: str, user_id: str = Depends(current_user)):
        return group_record(member_group(group_id, user_id))

    @app.patch("/v1/groups/{group_id}")
    async def rename_group(group_id: str, body: GroupEditBody, user_id: str = Depends(chatting_user)):
        group = member_group(group_id, user_id)
        # A private group: any member renames it, as any member adds. A public
        # one, which strangers join: its owner alone.
        if group.public and group.owner != user_id:
            raise error(403, "forbidden", "Only the owner changes a public group's name and description")
        if body.title is not None:
            store.rename_group(group_id, body.title)
        if body.description is not None:
            store.describe_group(group_id, body.description.strip())
        group = store.get_group(group_id)
        await push_group(group)
        return group_record(group)

    @app.post("/v1/groups/{group_id}/members")
    async def add_member(group_id: str, body: MemberBody, user_id: str = Depends(chatting_user)):
        group = member_group(group_id, user_id)
        needs_signature(group)
        if group.state:
            raise closed_group(group)
        may_bring(user_id, body.user_id)
        limit = settings.max_public_group_members if group.public else settings.max_group_members
        if len(group.members) >= limit:
            raise error(400, "too_many_members", "The group is full")
        if group.owner != user_id and store.is_banned(group_id, body.user_id):
            raise error(403, "banned", "The group's owner took this person out of the group")
        store.add_member(group_id, body.user_id)
        group = store.get_group(group_id)
        await push_group(group)
        return group_record(group)

    @app.delete("/v1/groups/{group_id}/members/{member}")
    async def remove_member(group_id: str, member: str, user_id: str = Depends(current_user)):
        group = member_group(group_id, user_id)
        if member != user_id and group.owner != user_id:
            raise error(403, "forbidden", "Only the owner removes other members")
        # Leaving needs no signature: who left is sent nothing any more.
        if member != user_id:
            needs_signature(group)
        store.remove_member(group_id, member)
        updated = store.get_group(group_id)
        await hub.send(member, {"type": "group.update", "group": removed_json(group, updated)})
        if updated:
            await push_group(updated)
        return {"status": "ok"}

    # Blocking: the owner takes someone out (when they are in) and keeps them
    # out - they cannot join a public group again, and no other member can
    # add them back - until unblocked.

    def owned_group(group_id: str, user_id: str):
        group = member_group(group_id, user_id)
        if group.owner != user_id:
            raise error(403, "forbidden", "Only the owner blocks and unblocks")
        return group

    @app.get("/v1/groups/{group_id}/blocked")
    async def list_blocked(group_id: str, user_id: str = Depends(current_user)):
        owned_group(group_id, user_id)
        return {"blocked": [user_json(u) for u in store.bans(group_id)]}

    @app.put("/v1/groups/{group_id}/blocked/{member}")
    async def block_member(group_id: str, member: str, body: BlockMemberBody | None = None,
                           session: Session = Depends(current_session)):
        user_id = session.user_id
        group = owned_group(group_id, user_id)
        if member == user_id:
            raise error(400, "invalid_request", "You cannot block yourself")
        if not store.get_user(member):
            raise error(404, "unknown_user", "No such user")
        if member in group.members and group.log_seq:
            if not body or body.entry is None:
                needs_signature(group)
            entry, state = checked_entry(group_id, body.entry, group.roster, user_id, session.device)
            if entry["action"] != "remove" or entry["subject"] != member:
                raise error(400, "invalid_entry", "The entry takes out the member who is blocked")
            store.ban(group_id, member)
            store.write_roster(group_id, entry, state)
            updated = store.get_group(group_id)
            await hub.send(member, {"type": "group.update", "group": removed_json(group, updated)})
            await push_group(updated)
            return {"status": "ok"}
        store.ban(group_id, member)
        if member in group.members:
            store.remove_member(group_id, member)
            updated = store.get_group(group_id)
            await hub.send(member, {"type": "group.update", "group": removed_json(group, updated)})
            await push_group(updated)
        return {"status": "ok"}

    @app.delete("/v1/groups/{group_id}/blocked/{member}")
    async def unblock_member(group_id: str, member: str, user_id: str = Depends(current_user)):
        owned_group(group_id, user_id)
        store.unban(group_id, member)
        return {"status": "ok"}

    # ---- offline queue -------------------------------------------------------


    def check_strangers(messages: list[OutgoingMessage], user_id: str) -> None:
        """Messages to people who have not accepted the sender: a few a day to
        each, to a few people a day. Refused as a whole, so that a request
        counts nothing that is not sent."""
        direct: dict[str, set[str]] = {}
        for m in messages:
            # (A copy for the writer's own other devices is nobody's request.)
            if not m.conversation.startswith(GROUP_PREFIX) and m.to != user_id:
                direct.setdefault(m.to, set()).add(m.message_id)
        waiting = {to: ids for to, ids in direct.items() if not lets_in(to, user_id)}
        if not waiting:
            return
        new = [to for to in waiting if store.count_sends(f"stranger:{user_id}:{to}", DAY) == 0]
        if len(new) + store.count_sends(f"strangers:{user_id}", DAY) > settings.strangers_per_day:
            raise error(403, "too_many_requests", "You wrote to %d new people today - more tomorrow"
                        % settings.strangers_per_day)
        for to, ids in waiting.items():
            if store.count_sends(f"stranger:{user_id}:{to}", DAY) + len(ids) > settings.messages_before_accepted:
                raise error(403, "not_accepted", "%s has not accepted your request yet"
                            % store.get_user(to).display_name)
        for to in new:
            store.note_send(f"strangers:{user_id}")
        for to, ids in waiting.items():
            for _ in ids:
                store.note_send(f"stranger:{user_id}:{to}")

    @app.post("/v1/messages")
    async def post_messages(body: MessagesBody, user_id: str = Depends(current_user)):
        if len(body.messages) > settings.max_batch:
            raise error(400, "too_many_messages", "At most %d copies per request" % settings.max_batch)
        # (Between the devices of one ID nobody is chatted with.)
        if any(m.to != user_id for m in body.messages):
            confirm_first(user_id)
        groups: dict[str, Any] = {}
        accepted: list[dict[str, Any]] = []
        for m in body.messages:
            if len(m.envelope.encode()) > settings.max_envelope_bytes:
                raise error(413, "too_large", "An envelope holds at most %d bytes" % settings.max_envelope_bytes)
            if m.conversation.startswith(GROUP_PREFIX):
                gid = m.conversation[len(GROUP_PREFIX):]
                if gid not in groups:
                    groups[gid] = store.get_group(gid)
                group = groups[gid]
                if not group or user_id not in group.members or m.to not in group.members:
                    raise error(403, "forbidden", "Sender and recipient must both be in the group")
                if group.state == "closed":
                    raise closed_group(group)
            elif not store.get_user(m.to):
                raise no_such_user(m.to, "No such user: " + m.to)
        check_strangers(body.messages, user_id)
        # A public group: so many messages a minute from one member (the
        # copies of one message, and a file's parts, count as one).
        now = time.time()
        for gid, group in groups.items():
            if not group.public:
                continue
            ids = {m.message_id for m in body.messages
                   if m.conversation == GROUP_PREFIX + gid and not m.message_id.startswith("c-")}
            recent = [(t, i) for t, i in public_posts.get((user_id, gid), []) if now - t < 60]
            known = {i for _, i in recent}
            fresh = ids - known
            if fresh and len(known) + len(fresh) > settings.public_posts_per_minute:
                raise error(429, "slow_down", "At most %d messages a minute in a public group"
                            % settings.public_posts_per_minute)
            public_posts[(user_id, gid)] = recent + [(now, i) for i in fresh]
        blocking = {to for to in {m.to for m in body.messages} if store.has_blocked(to, user_id)}
        lists = {to: store.device_state(to) for to in {m.to for m in body.messages}}
        for m in body.messages:
            # A copy is sealed for one device. One that is not on the
            # recipient's list - taken out since, or never there - is not
            # kept, and the sender is told: `gone`.
            if m.device not in lists[m.to].devices:
                accepted.append({"to": m.to, "device": m.device, "message_id": m.message_id, "id": None,
                                 "gone": True})
                continue
            queued_id = store.enqueue(m.to, m.device, user_id, m.message_id, m.conversation, m.envelope)
            accepted.append({"to": m.to, "device": m.device, "message_id": m.message_id, "id": queued_id})
            if m.to in blocking and not m.conversation.startswith(GROUP_PREFIX):
                # Taken and dropped: whoever is blocked is not told so.
                if queued_id is not None:
                    store.acknowledge(m.to, m.device, False, [queued_id])
                continue
            if queued_id is not None:
                await hub.send_device(m.to, m.device, {"type": "message.new", "message": {
                    "id": queued_id, "from": user_id, "message_id": m.message_id,
                    "conversation": m.conversation, "envelope": m.envelope,
                    "created_at": int(time.time())}})
        # How far each recipient's device list was when the copies were taken:
        # a sender whose copy of it is older reads it again, and seals the
        # same message for the devices that came on it meanwhile.
        return {"accepted": accepted, "devices": {to: state.seq for to, state in lists.items()}}

    @app.get("/v1/messages")
    async def get_messages(since: int = 0, session: Session = Depends(current_session)):
        """What waits for the calling device, and for no other."""
        return {"messages": store.pending(session.user_id, session.device, is_main(session), since)}

    @app.post("/v1/messages/ack")
    async def ack_messages(body: AckBody, session: Session = Depends(current_session)):
        return {"deleted": store.acknowledge(session.user_id, session.device, is_main(session), body.ids)}

    # ---- TURN ----------------------------------------------------------------

    @app.get("/v1/turn-credentials")
    async def turn_credentials(user_id: str = Depends(current_user)):
        servers: list[dict[str, str]] = [{"url": u} for u in settings.stun_urls]
        ttl = 0
        if settings.turn_secret and settings.turn_urls:
            # coturn "use-auth-secret": username = expiry:user, password =
            # base64(HMAC-SHA1(secret, username)).
            ttl = settings.turn_ttl_seconds
            username = "%d:%s" % (int(time.time()) + ttl, user_id)
            credential = base64.b64encode(
                hmac.new(settings.turn_secret.encode(), username.encode(), hashlib.sha1).digest()).decode()
            servers += [{"url": u, "username": username, "credential": credential} for u in settings.turn_urls]
        return {"ice_servers": servers, "ttl": ttl}

    # ---- Telegram ------------------------------------------------------------

    @app.get("/v1/telegram-credentials")
    async def telegram_credentials(user_id: str = Depends(current_user)):
        # The API ID and hash of this ChatCube's Telegram application
        # (my.telegram.org), kept in the relay's settings so they are changed
        # here, not built into the application or typed by the user. They are
        # not a secret from the signed-in user - every Telegram client carries
        # its application's keys - but only a signed-in one gets them.
        if not settings.telegram_api_id or not settings.telegram_api_hash:
            raise error(404, "not_configured", "This relay has no Telegram application keys")
        return {"api_id": settings.telegram_api_id, "api_hash": settings.telegram_api_hash}

    # ---- WebSocket -----------------------------------------------------------

    def may_type(user_id: str, to: str, conversation: str) -> bool:
        if waits_for_email(user_id):
            return False
        if not conversation.startswith(GROUP_PREFIX):
            return lets_in(to, user_id)
        group = store.get_group(conversation[len(GROUP_PREFIX):])
        return bool(group and user_id in group.members and to in group.members)

    @app.websocket("/v1/ws")
    async def websocket(ws: WebSocket):
        session = session_of(ws.headers.get("authorization", ""))
        if not session:
            await ws.close(code=4401)
            return
        user_id, device = session.user_id, session.device
        await ws.accept()
        first = hub.add(user_id, device, ws)
        try:
            store.note_device_seen(user_id, device)
            if first:
                # Kept now too: should this relay stop without a goodbye, the
                # time is from this connection, not from the one before.
                store.note_seen(user_id)
                await push_presence(user_id, True)
            await ws.send_json({"type": "hello", "user_id": user_id, "device": device,
                                "waits_for_email": waits_for_email(user_id)})
            while True:
                frame = await ws.receive_json()
                if not isinstance(frame, dict):
                    continue
                kind = frame.get("type")
                to = frame.get("to")
                if kind == "ping":
                    await ws.send_json({"type": "pong"})
                elif kind == "typing" and isinstance(to, str):
                    conversation = str(frame.get("conversation", ""))
                    if may_type(user_id, to, conversation):
                        await hub.send(to, {"type": "typing", "from": user_id, "conversation": conversation,
                                            "typing": bool(frame.get("typing"))})
                elif kind == "signal" and isinstance(to, str) and frame.get("kind") in SIGNAL_KINDS:
                    # A call or a direct link: only from someone let in - or
                    # between the devices of one ID (1.15.0), which link
                    # directly to hand each other the history. It goes to the
                    # sender's other devices, not back to the one it is from.
                    passed = {"type": "signal", "from": user_id, "kind": frame["kind"],
                              "session": str(frame.get("session", "")), "payload": frame.get("payload", "")}
                    if to == user_id:
                        delivered = await hub.send_others(user_id, device, passed)
                    else:
                        # (Nor to one that waits for its address: it could
                        # not answer, and the call would ring for nothing.)
                        delivered = not waits_for_email(user_id) and not waits_for_email(to) and \
                            lets_in(to, user_id) and await hub.send(to, passed)
                    if not delivered:
                        await ws.send_json({"type": "signal.undeliverable", "to": to,
                                            "session": str(frame.get("session", ""))})
                else:
                    await ws.send_json({"type": "error", "error": "unknown_frame"})
        except WebSocketDisconnect:
            pass
        except Exception:
            pass
        finally:
            # Out of the hub first: with the database away, nobody is to
            # look online whose connection has ended.
            last = hub.remove(user_id, device, ws)
            try:
                store.note_device_seen(user_id, device)
                if last:
                    await push_presence(user_id, False, store.note_seen(user_id))
            except Unavailable as e:
                log.warning("%s", e)

    return app
