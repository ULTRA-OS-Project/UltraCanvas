"""Storage: users, sessions, contacts, groups and the offline queue - on a
PostgreSQL server or in a file (database.py; the SQL here is what both know).

One connection, one lock: the relay is one process, and what it asks is
answered in a fraction of a millisecond - from an index, whatever the size of
the table. Tokens are stored as their SHA-256 only, so a copy of the database
opens no session. Envelopes are stored exactly as
the client sent them; nothing here can read them."""

from __future__ import annotations

import hashlib
import hmac
import json
import threading
import time
import uuid
from dataclasses import dataclass, field

from . import devices, roster
from .database import PHONE_DIGITS, make_indexes, open_database
from .migrations import migrate


def code_digest(key: str, code: str) -> str:
    return hashlib.sha256((key + "\n" + code).encode()).hexdigest()


def normalize_email(address: str) -> str:
    return address.strip().lower()


def normalize_phone(number: str) -> str:
    """"+49 (151) 2345-6789" -> "+4915123456789": what is compared and dialled."""
    digits = "".join(c for c in number if c.isdigit())
    return "+" + digits if digits else ""


@dataclass
class Contacts:
    email: str = ""
    phone: str = ""
    email_verified: bool = False
    phone_verified: bool = False
    # The last link for this address, the last code for this phone number,
    # could not be sent (relay 1.16).
    email_link_failed: bool = False
    phone_code_failed: bool = False

GROUP_PREFIX = "group:"


def hash_token(token: str) -> str:
    return hashlib.sha256(token.encode()).hexdigest()


@dataclass
class User:
    user_id: str
    public_key: bytes
    display_name: str
    # When they were last online, in Unix seconds (relay 1.7): 0 when it is
    # not known, or they do not share it.
    last_seen: int = 0


@dataclass
class Report:
    """What a user told the operator (relay 1.18). `messages` are the ones the
    reporter chose to show: the relay cannot read what it carries, so it is
    their word for them. `decision`: "" while nobody looked at it, then what
    the operator did."""
    report_id: str
    created_at: int
    reporter: str
    reported: str
    group_id: str
    reason: str
    note: str
    messages: list[dict]
    decision: str = ""
    decided_at: int | None = None
    decided_why: str = ""


@dataclass
class Contact:
    user: User
    accepted: bool          # by the owner of the list
    accepted_owner: bool    # the contact has accepted the owner


@dataclass
class Group:
    group_id: str
    title: str
    owner: str
    members: list[str]
    public: bool = False
    description: str = ""
    # One more with every change to the group (relay 1.6): a client keeps
    # the highest it has seen and drops an older record that arrives late.
    revision: int = 1
    # The signed log of who is in it (roster.py): its last entry's number and
    # hash, and the members it names; 0 for a group without one.
    log_seq: int = 0
    log_head: str = ""
    log_members: list[str] = field(default_factory=list)
    # "unlisted": public still, but offered to nobody new - its owner deleted
    # their ID. "closed": by the operator, nothing is sent in it any more.
    state: str = ""
    closed_why: str = ""

    @property
    def roster(self) -> roster.State:
        return roster.State(self.log_seq, self.log_head, self.owner, self.public, list(self.log_members))


class Store:
    def __init__(self, database: str, indexes: bool = True) -> None:
        """`database`: a file's path or a server's postgresql:// URL.
        `indexes=False` leaves out the ones of database.py (transfer.py makes
        them when the tables are full, which is quicker)."""
        self._db = open_database(database)
        self._lock = threading.Lock()
        with self._lock:
            # The schema, brought to this relay's version (migrations.py).
            self.migrations_applied = migrate(self._db)
            if self.kind == "postgresql":
                self._db.number_rows()
            self.indexes_made = make_indexes(self._db) if indexes else []

    @property
    def kind(self) -> str:
        """"postgresql" or "sqlite"."""
        return self._db.kind

    def close(self) -> None:
        with self._lock:
            self._db.close()

    # ---- users ---------------------------------------------------------------

    def add_user(self, user_id: str, public_key: bytes, display_name: str) -> bool:
        with self._lock:
            return self._db.execute(
                "INSERT INTO users(user_id, public_key, display_name, created_at) VALUES (?,?,?,?) "
                "ON CONFLICT DO NOTHING",
                (user_id, public_key, display_name, int(time.time()))).rowcount == 1

    def get_user(self, user_id: str) -> User | None:
        with self._lock:
            row = self._db.execute(
                "SELECT user_id, public_key, display_name, last_seen FROM users WHERE user_id=?",
                (user_id,)).fetchone()
        return User(row["user_id"], bytes(row["public_key"]), row["display_name"], row["last_seen"]) if row else None

    def set_display_name(self, user_id: str, display_name: str) -> None:
        with self._lock:
            self._db.execute("UPDATE users SET display_name=? WHERE user_id=?", (display_name, user_id))

    def set_uses_requests(self, user_id: str, uses: bool) -> None:
        """Whether this user's client asks before it lets someone in."""
        with self._lock:
            self._db.execute("UPDATE users SET requests=? WHERE user_id=?", (int(uses), user_id))

    def uses_requests(self, user_id: str) -> bool:
        with self._lock:
            row = self._db.execute("SELECT requests FROM users WHERE user_id=?", (user_id,)).fetchone()
        return bool(row and row["requests"])

    # ---- when a user was last online -------------------------------------------

    def note_seen(self, user_id: str) -> int:
        """The user is online, or was until now: the time kept. Answers it -
        0, and nothing kept, for one who does not share it."""
        now = int(time.time())
        with self._lock:
            cur = self._db.execute("UPDATE users SET last_seen=? WHERE user_id=? AND share_last_seen=1",
                                   (now, user_id))
        return now if cur.rowcount else 0

    def shares_last_seen(self, user_id: str) -> bool:
        with self._lock:
            row = self._db.execute("SELECT share_last_seen FROM users WHERE user_id=?", (user_id,)).fetchone()
        return bool(row and row["share_last_seen"])

    def set_share_last_seen(self, user_id: str, share: bool) -> bool:
        """Whether others are told when the user was last online. Turned off,
        the time kept is forgotten too, so there is none to tell. Answers
        whether that changed anything."""
        with self._lock:
            cur = self._db.execute(
                "UPDATE users SET share_last_seen=?, last_seen=CASE WHEN ?=1 THEN last_seen ELSE 0 END "
                "WHERE user_id=? AND share_last_seen<>?", (int(share), int(share), user_id, int(share)))
        return cur.rowcount > 0

    # ---- the owner's e-mail and phone, and their verification -------------------

    def get_contacts(self, user_id: str) -> Contacts:
        with self._lock:
            row = self._db.execute(
                "SELECT email, phone, email_verified, phone_verified, email_link_failed, phone_code_failed "
                "FROM recovery WHERE user_id=?", (user_id,)).fetchone()
        if not row:
            return Contacts()
        return Contacts(row["email"], row["phone"], bool(row["email_verified"]), bool(row["phone_verified"]),
                        bool(row["email_link_failed"]), bool(row["phone_code_failed"]))

    def set_contacts(self, user_id: str, email: str | None, phone: str | None) -> list[str]:
        """None leaves a field as it is; "" removes it. A field that changes
        is no longer verified. Answers the channels that changed to a value."""
        current = self.get_contacts(user_id)
        changed: list[str] = []
        new_email, email_ok, link_failed = current.email, current.email_verified, current.email_link_failed
        new_phone, phone_ok, code_failed = current.phone, current.phone_verified, current.phone_code_failed
        if email is not None and email != current.email:
            new_email, email_ok, link_failed = email, False, False
            if email:
                changed.append("email")
        if phone is not None and phone != current.phone:
            new_phone, phone_ok, code_failed = phone, False, False
            if phone:
                changed.append("phone")
        with self._lock:
            self._db.execute(
                "INSERT INTO recovery(user_id, email, phone, email_verified, phone_verified, email_link_failed, "
                "phone_code_failed, updated_at) VALUES (?,?,?,?,?,?,?,?) ON CONFLICT(user_id) DO UPDATE SET "
                "email=excluded.email, phone=excluded.phone, email_verified=excluded.email_verified, "
                "phone_verified=excluded.phone_verified, email_link_failed=excluded.email_link_failed, "
                "phone_code_failed=excluded.phone_code_failed, updated_at=excluded.updated_at",
                (user_id, new_email, new_phone, int(email_ok), int(phone_ok), int(link_failed), int(code_failed),
                 int(time.time())))
            for channel in ("email", "phone"):
                if channel not in changed and (email if channel == "email" else phone) == "":
                    self._db.execute("DELETE FROM codes WHERE key=?", (f"verify:{user_id}:{channel}",))
        return changed

    def mark_verified(self, user_id: str, channel: str) -> None:
        column = "email_verified" if channel == "email" else "phone_verified"
        with self._lock:
            self._db.execute(f"UPDATE recovery SET {column}=1 WHERE user_id=?", (user_id,))

    def note_confirmation(self, user_id: str, channel: str, address: str, sent: bool) -> None:
        """Whether the link or the code that confirms `address` went out -
        nothing when it was changed meanwhile: what is kept is about the one
        that is there."""
        failed, kept = (("email_link_failed", "email") if channel == "email" else ("phone_code_failed", "phone"))
        with self._lock:
            self._db.execute(f"UPDATE recovery SET {failed}=? WHERE user_id=? AND {kept}=?",
                             (int(not sent), user_id, address))

    def find_verified(self, address: str) -> str | None:
        """The user whose verified e-mail address or phone number this is."""
        with self._lock:
            if "@" in address:
                row = self._db.execute("SELECT user_id FROM recovery WHERE email_verified=1 AND lower(email)=?",
                                       (normalize_email(address),)).fetchone()
            else:
                wanted = normalize_phone(address)
                row = self._db.execute(f"SELECT user_id FROM recovery WHERE phone_verified=1 AND {PHONE_DIGITS}=?",
                                       (wanted[1:],)).fetchone() if wanted else None
        return row["user_id"] if row else None

    def find_unconfirmed(self, address: str) -> str | None:
        """The user who gave this e-mail address and never confirmed it. An
        address nobody confirmed may stand in several IDs: one that has a
        recovery copy first - it can be brought back - then the one that
        was used last (its address is given again at every sign-in)."""
        with self._lock:
            row = self._db.execute(
                "SELECT r.user_id FROM recovery r LEFT JOIN escrow e ON e.user_id=r.user_id "
                "WHERE r.email_verified=0 AND r.email<>'' AND lower(r.email)=? "
                "ORDER BY e.user_id IS NULL, r.updated_at DESC, r.user_id LIMIT 1",
                (normalize_email(address),)).fetchone()
        return row["user_id"] if row else None

    # ---- codes --------------------------------------------------------------------

    def put_code(self, key: str, code: str, ttl: int) -> None:
        with self._lock:
            self._db.execute(
                "INSERT INTO codes(key, digest, expires_at, attempts) VALUES (?,?,?,0) "
                "ON CONFLICT(key) DO UPDATE SET digest=excluded.digest, expires_at=excluded.expires_at, attempts=0",
                (key, code_digest(key, code), int(time.time()) + ttl))

    def take_code(self, key: str, code: str, max_attempts: int) -> bool:
        """True (and the code gone) when `code` is the one waiting under
        `key`; a wrong one counts, and the last allowed attempt spends it."""
        with self._lock:
            row = self._db.execute("SELECT digest, expires_at, attempts FROM codes WHERE key=?", (key,)).fetchone()
            if not row or row["expires_at"] < time.time():
                return False
            if hmac.compare_digest(row["digest"], code_digest(key, code)):
                self._db.execute("DELETE FROM codes WHERE key=?", (key,))
                return True
            if row["attempts"] + 1 >= max_attempts:
                self._db.execute("DELETE FROM codes WHERE key=?", (key,))
            else:
                self._db.execute("UPDATE codes SET attempts=attempts+1 WHERE key=?", (key,))
            return False

    def count_sends(self, key: str, within: int) -> int:
        with self._lock:
            row = self._db.execute("SELECT COUNT(*) AS n FROM sends WHERE key=? AND at>=?",
                                   (key, int(time.time()) - within)).fetchone()
        return int(row["n"])

    def note_send(self, key: str) -> None:
        with self._lock:
            self._db.execute("INSERT INTO sends(key, at) VALUES (?,?)", (key, int(time.time())))

    # ---- the paid plan of an ID (plans.py) -------------------------------------------

    def get_plan(self, user_id: str) -> dict | None:
        """{account, paid_until, checked_at}: the plan the ID's owner last
        showed a pass for - paid until then, which may be over."""
        with self._lock:
            row = self._db.execute("SELECT account, paid_until, checked_at FROM plans WHERE user_id=?",
                                   (user_id,)).fetchone()
        return dict(row) if row else None

    def plan_holder(self, account: str) -> str | None:
        """The ID this account vouches for."""
        with self._lock:
            row = self._db.execute("SELECT user_id FROM plans WHERE account=?", (account,)).fetchone()
        return row["user_id"] if row else None

    def put_plan(self, user_id: str, account: str, paid_until: int) -> None:
        """`account` vouches for `user_id`, and for nobody else any more; a
        plan `user_id` had from another account is replaced."""
        with self._lock:
            self._db.execute("DELETE FROM plans WHERE account=? OR user_id=?", (account, user_id))
            self._db.execute("INSERT INTO plans(user_id, account, paid_until, checked_at) VALUES (?,?,?,?)",
                             (user_id, account, paid_until, int(time.time())))

    # ---- the recovery copy of a key, and recoveries under way ------------------------

    def put_escrow(self, user_id: str, nonce: bytes, sealed: bytes) -> None:
        with self._lock:
            self._db.execute(
                "INSERT INTO escrow(user_id, nonce, sealed, updated_at) VALUES (?,?,?,?) "
                "ON CONFLICT(user_id) DO UPDATE SET nonce=excluded.nonce, sealed=excluded.sealed, "
                "updated_at=excluded.updated_at", (user_id, nonce, sealed, int(time.time())))

    def get_escrow(self, user_id: str) -> tuple[bytes, bytes] | None:
        with self._lock:
            row = self._db.execute("SELECT nonce, sealed FROM escrow WHERE user_id=?", (user_id,)).fetchone()
        return (bytes(row["nonce"]), bytes(row["sealed"])) if row else None

    def remove_escrow(self, user_id: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM escrow WHERE user_id=?", (user_id,))

    # ---- links e-mailed: confirming the address, approving a recovery ---------------

    def put_link(self, token: str, purpose: str, user_id: str, email: str, ttl: int,
                 recovery_id: str | None = None, detail: str = "") -> None:
        """A link's token, kept as its SHA-256 only. A new confirmation link
        replaces the ones before it for that user."""
        with self._lock:
            now = int(time.time())
            if purpose == "confirm":
                self._db.execute("DELETE FROM links WHERE user_id=? AND purpose='confirm'", (user_id,))
            self._db.execute(
                "INSERT INTO links(token_digest, purpose, user_id, email, recovery_id, detail, expires_at) "
                "VALUES (?,?,?,?,?,?,?)", (hash_token(token), purpose, user_id, email, recovery_id, detail, now + ttl))

    def find_link(self, token: str, purpose: str) -> dict | None:
        """The link behind `token` while it can still be used: not expired,
        not used. None otherwise."""
        with self._lock:
            row = self._db.execute(
                "SELECT user_id, email, recovery_id, detail, expires_at, used_at FROM links "
                "WHERE token_digest=? AND purpose=?", (hash_token(token), purpose)).fetchone()
        if not row or row["used_at"] is not None or row["expires_at"] < time.time():
            return None
        return dict(row)

    def use_link(self, token: str) -> bool:
        """Marks the link used; False when it already was (two clicks at once)."""
        with self._lock:
            cur = self._db.execute("UPDATE links SET used_at=? WHERE token_digest=? AND used_at IS NULL",
                                   (int(time.time()), hash_token(token)))
            return cur.rowcount == 1

    def start_recovery(self, recovery_id: str, user_id: str | None, poll_token: str, ttl: int,
                       requested_from: str, by_key: bool = False, channel: str = "email") -> None:
        """A recovery for `user_id` (None: an address nobody has - recorded
        anyway, so the answer is the same), which the asking computer polls
        with `poll_token`. `by_key`: that computer has the ID's key.
        `channel`: where its link went, "email" or "phone"."""
        with self._lock:
            now = int(time.time())
            self._db.execute(
                "INSERT INTO recoveries(recovery_id, user_id, poll_digest, expires_at, requested_from, by_key, "
                "channel) VALUES (?,?,?,?,?,?,?)",
                (recovery_id, user_id, hash_token(poll_token), now + ttl, requested_from, int(by_key), channel))

    RECOVERY_COLUMNS = ("recovery_id, user_id, poll_digest, approved_at, expires_at, requested_from, by_key, "
                        "channel, release_at, cancelled_at")

    def get_recovery(self, recovery_id: str) -> dict | None:
        with self._lock:
            row = self._db.execute(f"SELECT {self.RECOVERY_COLUMNS} FROM recoveries WHERE recovery_id=?",
                                   (recovery_id,)).fetchone()
        return dict(row) if row else None

    def approve_recovery(self, recovery_id: str, wait: int = 0, fetch: int = 0) -> bool:
        """The link's page was confirmed. `wait`: the ID is handed over only
        so many seconds from now (a recovery by the phone), and the recovery
        then lasts `fetch` seconds more, for the computer that asked to come
        for it."""
        with self._lock:
            now = int(time.time())
            if wait > 0:
                cur = self._db.execute(
                    "UPDATE recoveries SET approved_at=?, release_at=?, expires_at=? "
                    "WHERE recovery_id=? AND approved_at IS NULL AND cancelled_at IS NULL AND expires_at>=?",
                    (now, now + wait, now + wait + fetch, recovery_id, now))
            else:
                cur = self._db.execute(
                    "UPDATE recoveries SET approved_at=? "
                    "WHERE recovery_id=? AND approved_at IS NULL AND cancelled_at IS NULL AND expires_at>=?",
                    (now, recovery_id, now))
            return cur.rowcount == 1

    def waiting_recovery(self, user_id: str) -> dict | None:
        """The recovery by the phone that was confirmed for this ID and has
        not been fetched, stopped or run out: what its owner is warned of.
        The one handed over first, when there are several."""
        with self._lock:
            row = self._db.execute(
                f"SELECT {self.RECOVERY_COLUMNS} FROM recoveries WHERE user_id=? AND channel='phone' "
                "AND approved_at IS NOT NULL AND cancelled_at IS NULL AND expires_at>=? "
                "ORDER BY release_at LIMIT 1", (user_id, int(time.time()))).fetchone()
        return dict(row) if row else None

    def stop_recoveries(self, user_id: str) -> int:
        """The owner stops every recovery by the phone under way for the ID,
        confirmed or not; the links texted for them stop working. Answers how
        many there were. (The rows stay until they run out, so that the
        computer that asked is told what happened.)"""
        with self._lock:
            now = int(time.time())
            cur = self._db.execute(
                "UPDATE recoveries SET cancelled_at=? WHERE user_id=? AND channel='phone' "
                "AND cancelled_at IS NULL AND expires_at>=?", (now, user_id, now))
            self._db.execute(
                "UPDATE links SET used_at=COALESCE(used_at, ?) WHERE recovery_id IN "
                "(SELECT recovery_id FROM recoveries WHERE user_id=? AND cancelled_at IS NOT NULL)", (now, user_id))
            return cur.rowcount

    def end_recovery(self, recovery_id: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM recoveries WHERE recovery_id=?", (recovery_id,))
            self._db.execute("UPDATE links SET used_at=COALESCE(used_at, ?) WHERE recovery_id=?",
                             (int(time.time()), recovery_id))

    # ---- the terms of service (relay 1.18) ---------------------------------------

    def accepted_terms(self, user_id: str) -> str:
        """The version of the terms the owner accepted last, "" for none."""
        with self._lock:
            row = self._db.execute("SELECT terms FROM users WHERE user_id=?", (user_id,)).fetchone()
        return row["terms"] if row else ""

    def accept_terms(self, user_id: str, version: str) -> None:
        with self._lock:
            self._db.execute("UPDATE users SET terms=?, terms_at=? WHERE user_id=? AND terms<>?",
                             (version, int(time.time()), user_id, version))

    # ---- deleting an ID (relay 1.18) ---------------------------------------------

    def delete_user(self, user_id: str, nonce: str = "", signature: str = "") -> list[str] | None:
        """Everything kept about the ID goes, at once: its name, addresses,
        devices, contacts, blocks, sign-ins, its recovery copy, what waits for
        it and what it sent that nobody fetched yet, and its place in every
        group - a group left without members goes too. What stays: that this
        ID was deleted (so that no device brings it back), the entries it
        signed in the lists of groups others are in, and reports about it.
        Answers the groups that lost it and are still there; None when there
        is no such ID."""
        with self._lock:
            self._db.execute("BEGIN IMMEDIATE")
            try:
                if not self._db.execute("SELECT 1 FROM users WHERE user_id=?", (user_id,)).fetchone():
                    self._db.execute("ROLLBACK")
                    return None
                groups = [r["group_id"] for r in self._db.execute(
                    "SELECT group_id FROM group_members WHERE user_id=?", (user_id,))]
                self._db.execute("DELETE FROM group_members WHERE user_id=?", (user_id,))
                # A public group nobody owns is offered to nobody new: who
                # joins could not be taken out again.
                self._db.execute("UPDATE groups SET state='unlisted' WHERE owner=? AND public=1 AND state=''",
                                 (user_id,))
                left = []
                for group_id in groups:
                    if self._db.execute("SELECT 1 FROM group_members WHERE group_id=? LIMIT 1",
                                        (group_id,)).fetchone():
                        self._db.execute("UPDATE groups SET revision=revision+1 WHERE group_id=?", (group_id,))
                        left.append(group_id)
                        continue
                    for table in ("group_bans", "group_log", "groups"):
                        self._db.execute(f"DELETE FROM {table} WHERE group_id=?", (group_id,))
                    self._db.execute("DELETE FROM messages WHERE conversation=?", (GROUP_PREFIX + group_id,))
                for table, columns in (("messages", ("recipient", "sender")), ("contacts", ("owner", "contact")),
                                       ("blocks", ("owner", "blocked")), ("group_bans", ("user_id",)),
                                       ("sessions", ("user_id",)), ("prekeys", ("user_id",)),
                                       ("devices", ("user_id",)), ("device_log", ("user_id",)),
                                       ("escrow", ("user_id",)), ("authenticators", ("user_id",)),
                                       ("links", ("user_id",)), ("recoveries", ("user_id",)),
                                       ("recovery", ("user_id",)), ("plans", ("user_id",))):
                    for column in columns:
                        self._db.execute(f"DELETE FROM {table} WHERE {column}=?", (user_id,))
                # Codes and send counts are kept under names that hold the ID.
                for table in ("codes", "sends"):
                    self._db.execute(f"DELETE FROM {table} WHERE key LIKE ?", (f"%{user_id}%",))
                self._db.execute("UPDATE reports SET reporter='' WHERE reporter=?", (user_id,))
                self._db.execute("DELETE FROM users WHERE user_id=?", (user_id,))
                self._db.execute(
                    "INSERT INTO deleted_ids(user_id, deleted_at, nonce, signature) VALUES (?,?,?,?) "
                    "ON CONFLICT(user_id) DO UPDATE SET deleted_at=excluded.deleted_at, nonce=excluded.nonce, "
                    "signature=excluded.signature",
                    (user_id, int(time.time()), nonce, signature))
                self._db.execute("COMMIT")
            except Exception:
                self._db.execute("ROLLBACK")
                raise
        return left

    def deletion(self, user_id: str) -> dict | None:
        """That the ID was deleted, and what its key signed for it ("" when
        the owner had it deleted through the e-mailed link)."""
        with self._lock:
            row = self._db.execute("SELECT deleted_at, nonce, signature FROM deleted_ids WHERE user_id=?",
                                   (user_id,)).fetchone()
        return dict(row) if row else None

    # ---- what the operator does (relay 1.18; moderate.py) --------------------------

    def suspend(self, user_id: str, why: str) -> bool:
        """The ID is let in no more, and its sign-ins end. Nothing it has is
        deleted: the operator may be wrong."""
        with self._lock:
            cur = self._db.execute("UPDATE users SET suspended_at=COALESCE(suspended_at, ?), suspended_why=? "
                                   "WHERE user_id=?", (int(time.time()), why, user_id))
            if cur.rowcount:
                self._db.execute("DELETE FROM sessions WHERE user_id=?", (user_id,))
        return cur.rowcount > 0

    def unsuspend(self, user_id: str) -> bool:
        with self._lock:
            cur = self._db.execute("UPDATE users SET suspended_at=NULL, suspended_why='' "
                                   "WHERE user_id=? AND suspended_at IS NOT NULL", (user_id,))
        return cur.rowcount > 0

    def suspension(self, user_id: str) -> str | None:
        """Why the ID is blocked; None for one that is not."""
        with self._lock:
            row = self._db.execute("SELECT suspended_why FROM users WHERE user_id=? AND suspended_at IS NOT NULL",
                                   (user_id,)).fetchone()
        return row["suspended_why"] if row else None

    def suspended(self) -> list[tuple[str, str, int, str]]:
        """The blocked IDs: id, name, since when, why."""
        with self._lock:
            rows = self._db.execute("SELECT user_id, display_name, suspended_at, suspended_why FROM users "
                                    "WHERE suspended_at IS NOT NULL ORDER BY suspended_at").fetchall()
        return [(r["user_id"], r["display_name"], r["suspended_at"], r["suspended_why"]) for r in rows]

    def set_group_state(self, group_id: str, state: str, why: str = "") -> bool:
        with self._lock:
            cur = self._db.execute("UPDATE groups SET state=?, closed_why=?, revision=revision+1 WHERE group_id=?",
                                   (state, why, group_id))
        return cur.rowcount > 0

    # ---- reports (relay 1.18) ------------------------------------------------------

    def add_report(self, report: Report) -> None:
        with self._lock:
            self._db.execute(
                "INSERT INTO reports(report_id, created_at, reporter, reported, group_id, reason, note, messages) "
                "VALUES (?,?,?,?,?,?,?,?)",
                (report.report_id, report.created_at, report.reporter, report.reported, report.group_id,
                 report.reason, report.note, json.dumps(report.messages, ensure_ascii=False)))

    @staticmethod
    def _report(r) -> Report:
        return Report(r["report_id"], r["created_at"], r["reporter"], r["reported"], r["group_id"], r["reason"],
                      r["note"], json.loads(r["messages"]), r["decision"], r["decided_at"], r["decided_why"])

    def get_report(self, report_id: str) -> Report | None:
        with self._lock:
            row = self._db.execute("SELECT * FROM reports WHERE report_id=?", (report_id,)).fetchone()
        return self._report(row) if row else None

    def reports(self, everything: bool = False, reported: str = "") -> list[Report]:
        """The ones nobody decided yet - or all of them -, oldest first."""
        with self._lock:
            rows = self._db.execute("SELECT * FROM reports WHERE (?=1 OR decision='') AND (?='' OR reported=?) "
                                    "ORDER BY created_at, rowid", (int(everything), reported, reported)).fetchall()
        return [self._report(r) for r in rows]

    def decide_report(self, report_id: str, decision: str, why: str) -> bool:
        """False when it is not there, or was decided already."""
        with self._lock:
            cur = self._db.execute("UPDATE reports SET decision=?, decided_why=?, decided_at=? "
                                   "WHERE report_id=? AND decision=''", (decision, why, int(time.time()), report_id))
        return cur.rowcount > 0

    # ---- housekeeping ------------------------------------------------------------

    # Send counts are kept this long - longer than any rate limit looks back
    # (the codes and recovery links of thirty days, app.py).
    SENDS_KEPT_SECONDS = 31 * 24 * 3600

    def prune(self, reports_kept_seconds: int = 180 * 24 * 3600) -> dict[str, int]:
        """Deletes what can no longer be used: expired or used links, expired
        recoveries and codes, send counts older than any limit looks at,
        expired sessions, and reports decided longer ago than they are kept.
        Run at start and every hour. Answers how many rows went from each
        table."""
        now = int(time.time())
        steps = {
            "links": ("expires_at<? OR used_at IS NOT NULL", (now,)),
            "recoveries": ("expires_at<?", (now,)),
            "codes": ("expires_at<?", (now,)),
            "sends": ("at<?", (now - self.SENDS_KEPT_SECONDS,)),
            "sessions": ("expires_at<?", (now,)),
            "reports": ("decided_at<?", (now - reports_kept_seconds,)),
        }
        return {table: self._delete_in_steps(table, where, args) for table, (where, args) in steps.items()}

    STEP = 2000

    def _delete_in_steps(self, table: str, where: str, args: tuple) -> int:
        """Some rows at a time, so that whoever waits for the database gets
        their turn in between: there may be millions."""
        row, deleted = self._db.row_id, 0
        while True:
            with self._lock:
                n = self._db.execute(f"DELETE FROM {table} WHERE {row} IN "
                                     f"(SELECT {row} FROM {table} WHERE {where} LIMIT {self.STEP})", args).rowcount
            deleted += n
            if n < self.STEP:
                return deleted

    # ---- sessions ------------------------------------------------------------

    def add_session(self, token: str, user_id: str, device: str, ttl: int) -> int:
        """A sign-in of one device of the user."""
        expires = int(time.time()) + ttl
        with self._lock:
            self._db.execute("INSERT INTO sessions(token_hash, user_id, device, expires_at) VALUES (?,?,?,?)",
                             (hash_token(token), user_id, device, expires))
        return expires

    def session(self, token: str) -> tuple[str, str] | None:
        """Who is signed in with `token`: the user, and which device."""
        with self._lock:
            row = self._db.execute("SELECT user_id, device, expires_at FROM sessions WHERE token_hash=?",
                                   (hash_token(token),)).fetchone()
        if not row or row["expires_at"] < time.time():
            return None
        return row["user_id"], row["device"]

    def forget_device(self, user_id: str, device: str) -> None:
        """A device that left the list: its sign-ins, what waited for it and
        the keys it published go."""
        with self._lock:
            self._db.execute("DELETE FROM sessions WHERE user_id=? AND device=?", (user_id, device))
            self._db.execute("DELETE FROM messages WHERE recipient=? AND device=?", (user_id, device))
            self._db.execute("DELETE FROM prekeys WHERE user_id=? AND device=?", (user_id, device))

    def remove_session(self, token: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM sessions WHERE token_hash=?", (hash_token(token),))

    # ---- contacts ------------------------------------------------------------

    # A row says `contact` is on `owner`'s list: accepted, or - accepted=0 -
    # waiting there as a request the owner has not answered.

    def add_contact(self, owner: str, contact: str, accepted: bool = True) -> bool:
        """True when the contact is new to the owner's list, or a request there
        is accepted now. A request never takes an acceptance back."""
        with self._lock:
            cur = self._db.execute(
                "INSERT INTO contacts(owner, contact, created_at, accepted) VALUES (?,?,?,?) "
                "ON CONFLICT(owner, contact) DO UPDATE SET accepted=1 WHERE contacts.accepted=0 AND excluded.accepted=1",
                (owner, contact, int(time.time()), int(accepted)))
            return cur.rowcount > 0

    def has_accepted(self, owner: str, contact: str) -> bool:
        with self._lock:
            return self._db.execute("SELECT 1 FROM contacts WHERE owner=? AND contact=? AND accepted=1",
                                    (owner, contact)).fetchone() is not None

    def remove_contact(self, owner: str, contact: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM contacts WHERE owner=? AND contact=?", (owner, contact))

    def contacts(self, owner: str) -> list[Contact]:
        with self._lock:
            rows = self._db.execute(
                "SELECT u.user_id, u.public_key, u.display_name, u.last_seen, c.accepted, "
                "COALESCE(t.accepted, 0) AS accepted_owner FROM contacts c "
                "JOIN users u ON u.user_id = c.contact "
                "LEFT JOIN contacts t ON t.owner = c.contact AND t.contact = c.owner "
                "WHERE c.owner=? ORDER BY u.display_name", (owner,)).fetchall()
        return [Contact(User(r["user_id"], bytes(r["public_key"]), r["display_name"], r["last_seen"]),
                        bool(r["accepted"]), bool(r["accepted_owner"])) for r in rows]

    def watchers(self, user_id: str) -> list[str]:
        """Everyone who may know whether this user is online: whoever has them
        as a contact and was accepted by them, and whoever shares a private
        group with them - but nobody they blocked. A public group is no
        introduction."""
        with self._lock:
            rows = self._db.execute(
                "SELECT uid FROM (SELECT c.owner AS uid FROM contacts c "
                "JOIN contacts t ON t.owner = c.contact AND t.contact = c.owner AND t.accepted = 1 "
                "WHERE c.contact=? "
                "UNION SELECT m2.user_id FROM group_members m1 "
                "JOIN groups g ON g.group_id = m1.group_id AND g.public = 0 "
                "JOIN group_members m2 ON m1.group_id = m2.group_id "
                "WHERE m1.user_id=? AND m2.user_id<>?) "
                "AS seen WHERE uid NOT IN (SELECT blocked FROM blocks WHERE owner=?)",
                (user_id, user_id, user_id, user_id)).fetchall()
        return [r["uid"] for r in rows]

    # ---- the devices of an ID (devices.py) -------------------------------------

    def device_state(self, user_id: str) -> devices.State:
        """Where the user's device list stands; an empty state for none."""
        with self._lock:
            user = self._db.execute("SELECT device_seq, device_head FROM users WHERE user_id=?",
                                    (user_id,)).fetchone()
            rows = self._db.execute("SELECT device, public_key, main, removed_at FROM devices WHERE user_id=? "
                                    "ORDER BY rowid", (user_id,)).fetchall()
        if not user or not user["device_seq"]:
            return devices.State()
        present = {r["device"]: r["public_key"] for r in rows if r["removed_at"] is None}
        main = next((r["device"] for r in rows if r["main"] and r["removed_at"] is None), "")
        return devices.State(user["device_seq"], user["device_head"], main, present,
                             [r["device"] for r in rows if r["removed_at"] is not None])

    def write_device_entry(self, user_id: str, entry: dict, state: devices.State) -> None:
        """A checked entry into the user's device list, and the devices as
        they are after it."""
        now = int(time.time())
        with self._lock:
            self._db.execute("BEGIN")
            try:
                self._db.execute("INSERT INTO device_log(user_id, seq, entry) VALUES (?,?,?)",
                                 (user_id, entry["seq"], json.dumps(entry, separators=(",", ":"))))
                self._db.executemany(
                    "INSERT INTO devices(user_id, device, public_key, added_at) VALUES (?,?,?,?) "
                    "ON CONFLICT DO NOTHING",
                    [(user_id, device, key, now) for device, key in state.devices.items()])
                self._db.execute("UPDATE devices SET main=CASE WHEN device=? THEN 1 ELSE 0 END WHERE user_id=?", (state.main, user_id))
                self._db.executemany(
                    "UPDATE devices SET removed_at=COALESCE(removed_at, ?), main=0 WHERE user_id=? AND device=?",
                    [(now, user_id, device) for device in state.removed])
                self._db.execute("UPDATE users SET device_seq=?, device_head=? WHERE user_id=?",
                                 (state.seq, state.head, user_id))
                self._db.execute("COMMIT")
            except Exception:
                self._db.execute("ROLLBACK")
                raise

    def own_devices(self, user_id: str) -> list[dict]:
        """The devices on the user's list as their owner sees them: the main
        one first, then in the order they were added."""
        with self._lock:
            rows = self._db.execute(
                "SELECT device, name, main, added_at, last_seen, logged_out_at, logged_out_by FROM devices "
                "WHERE user_id=? AND removed_at IS NULL ORDER BY main DESC, rowid", (user_id,)).fetchall()
        return [{"device": r["device"], "name": r["name"], "main": bool(r["main"]), "added_at": r["added_at"],
                 "last_seen": r["last_seen"], "logged_out_at": r["logged_out_at"] or 0,
                 "logged_out_by": r["logged_out_by"]} for r in rows]

    def removed_device_key(self, user_id: str, device: str) -> str | None:
        """The key of a device that was on the user's list and is not any more."""
        with self._lock:
            row = self._db.execute("SELECT public_key FROM devices WHERE user_id=? AND device=? AND "
                                   "removed_at IS NOT NULL", (user_id, device)).fetchone()
        return row["public_key"] if row else None

    # ---- the emergency logout ---------------------------------------------------
    # A device its owner had logged out is on the list still - only the ID's
    # main device takes one off it - but the relay lets it in no more.

    def log_device_out(self, user_id: str, device: str, by: str) -> bool:
        """True when the device was on the list and not logged out yet. Its sign-ins end."""
        with self._lock:
            cur = self._db.execute(
                "UPDATE devices SET logged_out_at=?, logged_out_by=? WHERE user_id=? AND device=? AND "
                "removed_at IS NULL AND logged_out_at IS NULL", (int(time.time()), by, user_id, device))
            if cur.rowcount:
                self._db.execute("DELETE FROM sessions WHERE user_id=? AND device=?", (user_id, device))
        return cur.rowcount > 0

    def let_device_in(self, user_id: str, device: str) -> bool:
        with self._lock:
            cur = self._db.execute(
                "UPDATE devices SET logged_out_at=NULL, logged_out_by='' WHERE user_id=? AND device=? AND "
                "removed_at IS NULL AND logged_out_at IS NOT NULL", (user_id, device))
        return cur.rowcount > 0

    # The authenticator whose code confirms a logout, for an owner who chose
    # that over the e-mailed link. Its secret is sealed by the caller.

    def put_authenticator(self, user_id: str, nonce: bytes, sealed: bytes) -> None:
        with self._lock:
            self._db.execute(
                "INSERT INTO authenticators(user_id, nonce, sealed, last_step, created_at) VALUES (?,?,?,0,?) "
                "ON CONFLICT(user_id) DO UPDATE SET nonce=excluded.nonce, sealed=excluded.sealed, last_step=0, "
                "created_at=excluded.created_at", (user_id, nonce, sealed, int(time.time())))

    def get_authenticator(self, user_id: str) -> tuple[bytes, bytes] | None:
        with self._lock:
            row = self._db.execute("SELECT nonce, sealed FROM authenticators WHERE user_id=?", (user_id,)).fetchone()
        return (bytes(row["nonce"]), bytes(row["sealed"])) if row else None

    def has_authenticator(self, user_id: str) -> bool:
        with self._lock:
            return self._db.execute("SELECT 1 FROM authenticators WHERE user_id=?", (user_id,)).fetchone() is not None

    def take_authenticator_step(self, user_id: str, step: int) -> bool:
        """Marks the code of half minute `step` as used. False when it, or a
        later one, was used already - also by a request racing this one."""
        with self._lock:
            cur = self._db.execute("UPDATE authenticators SET last_step=? WHERE user_id=? AND last_step<?",
                                   (step, user_id, step))
        return cur.rowcount > 0

    def remove_authenticator(self, user_id: str) -> bool:
        with self._lock:
            cur = self._db.execute("DELETE FROM authenticators WHERE user_id=?", (user_id,))
        return cur.rowcount > 0

    def logged_out(self, user_id: str) -> list[str]:
        """The devices on the user's list that are logged out."""
        with self._lock:
            rows = self._db.execute("SELECT device FROM devices WHERE user_id=? AND removed_at IS NULL AND "
                                    "logged_out_at IS NOT NULL ORDER BY rowid", (user_id,)).fetchall()
        return [r["device"] for r in rows]

    def device_name(self, user_id: str, device: str) -> str:
        with self._lock:
            row = self._db.execute("SELECT name FROM devices WHERE user_id=? AND device=?",
                                   (user_id, device)).fetchone()
        return row["name"] if row else ""

    def name_device(self, user_id: str, device: str, name: str) -> bool:
        with self._lock:
            cur = self._db.execute("UPDATE devices SET name=? WHERE user_id=? AND device=? AND removed_at IS NULL",
                                   (name, user_id, device))
        return cur.rowcount > 0

    def note_device_seen(self, user_id: str, device: str) -> None:
        """The device is connected, or was until now."""
        with self._lock:
            self._db.execute("UPDATE devices SET last_seen=? WHERE user_id=? AND device=?",
                             (int(time.time()), user_id, device))

    def device_log(self, user_id: str, since: int = 0, limit: int = 500) -> list[dict]:
        """The entries after number `since`, oldest first."""
        with self._lock:
            rows = self._db.execute("SELECT entry FROM device_log WHERE user_id=? AND seq>? ORDER BY seq LIMIT ?",
                                    (user_id, since, limit)).fetchall()
        return [json.loads(r["entry"]) for r in rows]

    def main_was_replaced(self, user_id: str) -> bool:
        """Whether the ID had another main device than the one its list began
        with. (That one cannot have come back in between: a device that was
        taken out stays out - devices.apply -, and returns as a new one.)"""
        with self._lock:
            row = self._db.execute("SELECT entry FROM device_log WHERE user_id=? AND seq=1", (user_id,)).fetchone()
            main = self._db.execute("SELECT device FROM devices WHERE user_id=? AND main=1 AND removed_at IS NULL",
                                    (user_id,)).fetchone()
        return bool(row and main and json.loads(row["entry"])["device"] != main["device"])

    def device_entry(self, user_id: str, action: str, device: str) -> dict | None:
        """The entry that did `action` to `device`."""
        for entry in reversed(self.device_log(user_id, 0, 10 ** 6)):
            if entry["action"] == action and entry["device"] == device:
                return entry
        return None

    def share_a_group(self, one: str, other: str) -> bool:
        """Whether the two are members of one group, private or public."""
        with self._lock:
            return self._db.execute(
                "SELECT 1 FROM group_members a JOIN group_members b ON a.group_id = b.group_id "
                "WHERE a.user_id=? AND b.user_id=? LIMIT 1", (one, other)).fetchone() is not None

    # ---- prekeys ---------------------------------------------------------------

    def set_prekeys(self, user_id: str, device: str, prekeys: str) -> None:
        with self._lock:
            self._db.execute("INSERT INTO prekeys(user_id, device, prekeys, updated_at) VALUES (?,?,?,?) "
                             "ON CONFLICT(user_id, device) DO UPDATE SET prekeys=excluded.prekeys, "
                             "updated_at=excluded.updated_at", (user_id, device, prekeys, int(time.time())))

    def prekeys(self, user_ids: list[str]) -> dict[str, dict[str, str]]:
        """Of those who have any: user id -> device -> the JSON it sent, for
        the devices on the user's list."""
        out: dict[str, dict[str, str]] = {}
        with self._lock:
            for user_id in user_ids:
                rows = self._db.execute(
                    "SELECT p.device, p.prekeys FROM prekeys p JOIN devices d "
                    "ON d.user_id = p.user_id AND d.device = p.device AND d.removed_at IS NULL "
                    "WHERE p.user_id=?", (user_id,)).fetchall()
                if rows:
                    out[user_id] = {r["device"]: r["prekeys"] for r in rows}
        return out

    # ---- blocks ----------------------------------------------------------------

    def block(self, owner: str, blocked: str) -> None:
        """Nothing from `blocked` reaches `owner`; they are off the list too."""
        with self._lock:
            self._db.execute("INSERT INTO blocks(owner, blocked, created_at) VALUES (?,?,?) ON CONFLICT DO NOTHING",
                             (owner, blocked, int(time.time())))
            self._db.execute("DELETE FROM contacts WHERE owner=? AND contact=?", (owner, blocked))
            self._db.execute("DELETE FROM messages WHERE recipient=? AND sender=? AND conversation NOT LIKE ?",
                             (owner, blocked, GROUP_PREFIX + "%"))

    def unblock(self, owner: str, blocked: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM blocks WHERE owner=? AND blocked=?", (owner, blocked))

    def has_blocked(self, owner: str, other: str) -> bool:
        with self._lock:
            return self._db.execute("SELECT 1 FROM blocks WHERE owner=? AND blocked=?",
                                    (owner, other)).fetchone() is not None

    def blocked(self, owner: str) -> list[User]:
        with self._lock:
            rows = self._db.execute(
                "SELECT u.user_id, u.public_key, u.display_name FROM blocks b "
                "JOIN users u ON u.user_id = b.blocked WHERE b.owner=? ORDER BY u.display_name",
                (owner,)).fetchall()
        return [User(r["user_id"], bytes(r["public_key"]), r["display_name"]) for r in rows]

    # ---- groups --------------------------------------------------------------

    def create_group(self, owner: str, title: str, members: list[str], group_id: str = "") -> Group:
        group_id = group_id or uuid.uuid4().hex
        everyone = list(dict.fromkeys([owner] + members))
        with self._lock:
            self._db.execute("BEGIN")
            try:
                self._db.execute("INSERT INTO groups(group_id, title, owner, created_at) VALUES (?,?,?,?)",
                                 (group_id, title, owner, int(time.time())))
                self._db.executemany("INSERT INTO group_members(group_id, user_id) VALUES (?,?)",
                                     [(group_id, m) for m in everyone])
                self._db.execute("COMMIT")
            except Exception:
                self._db.execute("ROLLBACK")
                raise
        return Group(group_id, title, owner, everyone)

    def get_group(self, group_id: str) -> Group | None:
        with self._lock:
            row = self._db.execute(
                "SELECT group_id, title, owner, public, description, revision, log_seq, log_head, log_members, "
                "state, closed_why FROM groups WHERE group_id=?",
                (group_id,)).fetchone()
            if not row:
                return None
            members = [r["user_id"] for r in self._db.execute(
                "SELECT user_id FROM group_members WHERE group_id=? ORDER BY rowid", (group_id,))]
        return Group(row["group_id"], row["title"], row["owner"], members, bool(row["public"]), row["description"],
                     row["revision"], row["log_seq"], row["log_head"],
                     [m for m in row["log_members"].split(",") if m], row["state"], row["closed_why"])

    def groups_of(self, user_id: str) -> list[Group]:
        with self._lock:
            ids = [r["group_id"] for r in self._db.execute(
                "SELECT group_id FROM group_members WHERE user_id=?", (user_id,))]
        return [g for g in (self.get_group(i) for i in ids) if g]

    # Every change below bumps the group's revision in the same statement or
    # transaction as the change itself, so no two states share a revision.
    # One that changes nothing (a member added twice) leaves it as it is.

    def write_roster(self, group_id: str, entry: dict, state: roster.State) -> None:
        """A checked entry into the group's log, and what it does to the group:
        whom it brings, whom it takes out, whether the group is public."""
        with self._lock:
            self._db.execute("BEGIN")
            try:
                before = self._db.execute("SELECT log_members FROM groups WHERE group_id=?", (group_id,)).fetchone()
                named = {m for m in before["log_members"].split(",") if m}
                self._db.execute("INSERT INTO group_log(group_id, seq, entry) VALUES (?,?,?)",
                                 (group_id, entry["seq"], json.dumps(entry, separators=(",", ":"))))
                self._db.executemany("INSERT INTO group_members(group_id, user_id) VALUES (?,?) ON CONFLICT DO NOTHING",
                                     [(group_id, m) for m in state.members if m not in named]
                                     + ([(group_id, entry["subject"])] if entry["action"] in ("add", "join") else []))
                gone = (named - set(state.members)) | (
                    {entry["subject"]} if entry["action"] in ("remove", "leave") else set())
                self._db.executemany("DELETE FROM group_members WHERE group_id=? AND user_id=?",
                                     [(group_id, m) for m in gone])
                self._db.execute("UPDATE groups SET public=?, log_seq=?, log_head=?, log_members=?, "
                                 "revision=revision+1 WHERE group_id=?",
                                 (int(state.public), state.seq, state.head, ",".join(state.members), group_id))
                self._db.execute("COMMIT")
            except Exception:
                self._db.execute("ROLLBACK")
                raise

    def group_log(self, group_id: str, since: int = 0, limit: int = 500) -> list[dict]:
        """The entries after number `since`, oldest first."""
        with self._lock:
            rows = self._db.execute("SELECT entry FROM group_log WHERE group_id=? AND seq>? ORDER BY seq LIMIT ?",
                                    (group_id, since, limit)).fetchall()
        return [json.loads(r["entry"]) for r in rows]

    def rename_group(self, group_id: str, title: str) -> None:
        with self._lock:
            self._db.execute("UPDATE groups SET title=?, revision=revision+1 WHERE group_id=?", (title, group_id))

    def describe_group(self, group_id: str, description: str) -> None:
        with self._lock:
            self._db.execute("UPDATE groups SET description=?, revision=revision+1 WHERE group_id=?",
                             (description, group_id))

    def _change_members(self, group_id: str, statement: str, user_id: str) -> None:
        with self._lock:
            self._db.execute("BEGIN")
            try:
                if self._db.execute(statement, (group_id, user_id)).rowcount:
                    self._db.execute("UPDATE groups SET revision=revision+1 WHERE group_id=?", (group_id,))
                self._db.execute("COMMIT")
            except Exception:
                self._db.execute("ROLLBACK")
                raise

    def add_member(self, group_id: str, user_id: str) -> None:
        self._change_members(group_id, "INSERT INTO group_members(group_id, user_id) VALUES (?,?) "
                                       "ON CONFLICT DO NOTHING", user_id)

    def remove_member(self, group_id: str, user_id: str) -> None:
        self._change_members(group_id, "DELETE FROM group_members WHERE group_id=? AND user_id=?", user_id)

    def set_group_public(self, group_id: str, public: bool) -> None:
        with self._lock:
            self._db.execute("UPDATE groups SET public=?, revision=revision+1 WHERE group_id=?",
                             (1 if public else 0, group_id))

    def public_groups(self, query: str = "", limit: int = 100) -> list[dict]:
        """The public groups, the biggest first: id, title, owner, how many
        are in it. `query` keeps those whose title holds it (any case)."""
        like = "%" + query.replace("!", "!!").replace("%", "!%").replace("_", "!_") + "%"
        with self._lock:
            rows = self._db.execute(
                "SELECT g.group_id, g.title, g.owner, g.description, COUNT(m.user_id) AS members FROM groups g "
                "LEFT JOIN group_members m ON m.group_id = g.group_id "
                "WHERE g.public=1 AND g.state='' AND lower(g.title) LIKE lower(?) ESCAPE '!' "
                "GROUP BY g.group_id ORDER BY members DESC, lower(g.title) LIMIT ?",
                (like, limit)).fetchall()
        return [{"group_id": r["group_id"], "title": r["title"], "owner": r["owner"],
                 "description": r["description"], "member_count": r["members"]} for r in rows]

    def ban(self, group_id: str, user_id: str) -> None:
        with self._lock:
            self._db.execute("INSERT INTO group_bans(group_id, user_id) VALUES (?,?) ON CONFLICT DO NOTHING",
                             (group_id, user_id))

    def unban(self, group_id: str, user_id: str) -> None:
        with self._lock:
            self._db.execute("DELETE FROM group_bans WHERE group_id=? AND user_id=?", (group_id, user_id))

    def bans(self, group_id: str) -> list[User]:
        with self._lock:
            rows = self._db.execute(
                "SELECT u.user_id, u.public_key, u.display_name FROM group_bans b "
                "JOIN users u ON u.user_id = b.user_id WHERE b.group_id=? ORDER BY u.display_name",
                (group_id,)).fetchall()
        return [User(r["user_id"], bytes(r["public_key"]), r["display_name"]) for r in rows]

    def is_banned(self, group_id: str, user_id: str) -> bool:
        with self._lock:
            return self._db.execute("SELECT 1 FROM group_bans WHERE group_id=? AND user_id=?",
                                    (group_id, user_id)).fetchone() is not None

    # ---- offline queue -------------------------------------------------------

    # A copy waits for one device of its recipient. What waited before there
    # were devices has '' for its device: it is the main device's.

    def enqueue(self, recipient: str, device: str, sender: str, message_id: str, conversation: str,
                envelope: str) -> int | None:
        """Queues one copy. Returns its id, or None when that device already
        holds this message id (a resend after a lost answer)."""
        with self._lock:
            return self._db.insert(
                "INSERT INTO messages(recipient, device, sender, message_id, conversation, envelope, created_at) "
                "VALUES (?,?,?,?,?,?,?) ON CONFLICT DO NOTHING",
                (recipient, device, sender, message_id, conversation, envelope, int(time.time())))

    @staticmethod
    def _devices_of(device: str, is_main: bool) -> tuple[str, ...]:
        return (device, "") if is_main else (device,)

    def pending(self, recipient: str, device: str, is_main: bool, since: int, limit: int = 500) -> list[dict]:
        """What waits for `device`; for the main one, what waited before
        there were devices too."""
        mine = self._devices_of(device, is_main)
        with self._lock:
            rows = self._db.execute(
                "SELECT id, sender, message_id, conversation, envelope, created_at FROM messages "
                f"WHERE recipient=? AND device IN ({','.join('?' * len(mine))}) AND id>? ORDER BY id LIMIT ?",
                (recipient, *mine, since, limit)).fetchall()
        return [{"id": r["id"], "from": r["sender"], "message_id": r["message_id"],
                 "conversation": r["conversation"], "envelope": r["envelope"],
                 "created_at": r["created_at"]} for r in rows]

    def acknowledge(self, recipient: str, device: str, is_main: bool, ids: list[int]) -> int:
        """Deletes copies `device` has: its own, never another device's."""
        if not ids:
            return 0
        mine = self._devices_of(device, is_main)
        with self._lock:
            cur = self._db.executemany(
                f"DELETE FROM messages WHERE recipient=? AND device IN ({','.join('?' * len(mine))}) AND id=?",
                [(recipient, *mine, i) for i in ids])
            return cur.rowcount

    def expire(self, max_age_seconds: int) -> int:
        cutoff = int(time.time()) - max_age_seconds
        n = self._delete_in_steps("messages", "created_at<?", (cutoff,))
        self._delete_in_steps("sessions", "expires_at<?", (int(time.time()),))
        return n
