"""The pool's database, on SQLite: who gives, who receives, and how much.

Donors (people who lend a computer or an AI API), the institutions that
receive (universities, schools), their access keys, the counts per day and
the reports about an answer. What is asked and what is answered is never
written here - only that a question was answered, by which donor, how long
it took and how many tokens it was.

Tokens and access keys are kept as their SHA-256 only and shown once, when
they are made."""

from __future__ import annotations

import hashlib
import math
import re
import secrets
import sqlite3
import threading
import time
from typing import Any

STATUSES = ("pending", "approved", "suspended")
INSTITUTION_KINDS = ("university", "school")

# A donor is shown on the map to about a hundred kilometres, an institution
# to about ten: a town, never a house.
DONOR_GRID = 1.0
# What an institution that applied starts with; the administrator changes it.
APPLICANT_DAILY_TOKENS = 2_000_000
INSTITUTION_GRID = 0.1

# No 0/O, 1/I/L, U: an access key is read off a slip of paper and typed.
KEY_ALPHABET = "23456789ABCDEFGHJKMNPQRSTVWXYZ"


class StoreError(Exception):
    """A request the pool refuses: `code` is the API's error name."""

    def __init__(self, code: str, description: str, status: int = 400) -> None:
        super().__init__(description)
        self.code = code
        self.description = description
        self.status = status


def now_iso(at: float | None = None) -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(at if at is not None else time.time()))


def today() -> str:
    return time.strftime("%Y-%m-%d", time.gmtime())


def hash_token(token: str) -> str:
    return hashlib.sha256(token.encode("utf-8")).hexdigest()


def new_token(prefix: str) -> str:
    return f"{prefix}_{secrets.token_urlsafe(24)}"


def new_access_key() -> str:
    letters = "".join(secrets.choice(KEY_ALPHABET) for _ in range(16))
    return "UAP-" + "-".join(letters[i:i + 4] for i in range(0, 16, 4))


def normal_key(key: str) -> str:
    """An access key as it was made, however it was typed."""
    letters = re.sub(r"[^A-Z0-9]", "", (key or "").upper())
    if letters.startswith("UAP"):
        letters = letters[3:]
    if len(letters) != 16:
        return key or ""
    return "UAP-" + "-".join(letters[i:i + 4] for i in range(0, 16, 4))


def text(value: Any, what: str, longest: int = 120, needed: bool = False) -> str:
    if value is None:
        value = ""
    if not isinstance(value, str):
        raise StoreError("invalid_request", f"{what} is a text")
    value = " ".join(value.split())
    if needed and not value:
        raise StoreError("invalid_request", f"{what} is missing")
    if len(value) > longest:
        raise StoreError("invalid_request", f"{what} is at most {longest} characters")
    return value


def number(value: Any, what: str, largest: int = 10 ** 12) -> int:
    if value is None:
        return 0
    if isinstance(value, bool) or not isinstance(value, int) or value < 0 or value > largest:
        raise StoreError("invalid_request", f"{what} is a whole number from 0 to {largest}")
    return value


def place(latitude: Any, longitude: Any, grid: float) -> tuple[float | None, float | None]:
    """A place to the grid it is shown at; nothing finer is ever kept."""
    if latitude is None or longitude is None:
        return None, None
    for value, limit, what in ((latitude, 90, "latitude"), (longitude, 180, "longitude")):
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or abs(value) > limit:
            raise StoreError("invalid_request", f"{what} is a number of degrees up to {limit}")
    return round(round(latitude / grid) * grid, 4), round(round(longitude / grid) * grid, 4)


class Store:
    def __init__(self, path: str) -> None:
        self._db = sqlite3.connect(path, check_same_thread=False, isolation_level=None)
        self._db.row_factory = sqlite3.Row
        self._lock = threading.RLock()
        self._db.execute("PRAGMA journal_mode=WAL")
        self._db.execute("PRAGMA foreign_keys=ON")
        self._db.executescript("""
            CREATE TABLE IF NOT EXISTS donors (
                id TEXT PRIMARY KEY, name TEXT NOT NULL, contact TEXT NOT NULL DEFAULT '',
                country TEXT NOT NULL DEFAULT '', place TEXT NOT NULL DEFAULT '',
                latitude REAL, longitude REAL, on_map INTEGER NOT NULL DEFAULT 1,
                status TEXT NOT NULL, token_hash TEXT NOT NULL UNIQUE,
                created_at TEXT NOT NULL, last_seen_at TEXT NOT NULL DEFAULT '',
                failed_checks INTEGER NOT NULL DEFAULT 0);
            CREATE TABLE IF NOT EXISTS invites (
                code_hash TEXT PRIMARY KEY, id TEXT NOT NULL UNIQUE, note TEXT NOT NULL DEFAULT '',
                uses_left INTEGER NOT NULL, created_at TEXT NOT NULL);
            CREATE TABLE IF NOT EXISTS institutions (
                id TEXT PRIMARY KEY, name TEXT NOT NULL, kind TEXT NOT NULL, contact TEXT NOT NULL DEFAULT '',
                note TEXT NOT NULL DEFAULT '', country TEXT NOT NULL DEFAULT '', place TEXT NOT NULL DEFAULT '',
                latitude REAL, longitude REAL, on_map INTEGER NOT NULL DEFAULT 1, status TEXT NOT NULL,
                daily_tokens INTEGER NOT NULL DEFAULT 0, allow_api INTEGER NOT NULL DEFAULT 0,
                system_prompt TEXT NOT NULL DEFAULT '', token_hash TEXT UNIQUE, created_at TEXT NOT NULL);
            CREATE TABLE IF NOT EXISTS access_keys (
                id TEXT PRIMARY KEY, institution_id TEXT NOT NULL REFERENCES institutions(id) ON DELETE CASCADE,
                label TEXT NOT NULL, daily_tokens INTEGER NOT NULL DEFAULT 0, key_hash TEXT NOT NULL UNIQUE,
                created_at TEXT NOT NULL, last_used_at TEXT NOT NULL DEFAULT '');
            CREATE TABLE IF NOT EXISTS received (
                day TEXT NOT NULL, institution_id TEXT NOT NULL REFERENCES institutions(id) ON DELETE CASCADE,
                key_id TEXT NOT NULL, answers INTEGER NOT NULL DEFAULT 0, input_tokens INTEGER NOT NULL DEFAULT 0,
                output_tokens INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (day, institution_id, key_id));
            CREATE TABLE IF NOT EXISTS given (
                day TEXT NOT NULL, donor_id TEXT NOT NULL REFERENCES donors(id) ON DELETE CASCADE,
                answers INTEGER NOT NULL DEFAULT 0, input_tokens INTEGER NOT NULL DEFAULT 0,
                output_tokens INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (day, donor_id));
            CREATE TABLE IF NOT EXISTS answers (
                id TEXT PRIMARY KEY, at REAL NOT NULL, donor_id TEXT NOT NULL, institution_id TEXT NOT NULL,
                key_id TEXT NOT NULL, model TEXT NOT NULL, kind TEXT NOT NULL, output_tokens INTEGER NOT NULL,
                milliseconds INTEGER NOT NULL);
            CREATE INDEX IF NOT EXISTS answers_at ON answers(at);
            CREATE TABLE IF NOT EXISTS reports (
                id TEXT PRIMARY KEY, at TEXT NOT NULL, answer_id TEXT NOT NULL, donor_id TEXT NOT NULL,
                institution_id TEXT NOT NULL, model TEXT NOT NULL, note TEXT NOT NULL DEFAULT '',
                closed INTEGER NOT NULL DEFAULT 0);
            CREATE TABLE IF NOT EXISTS samples (
                at INTEGER PRIMARY KEY, computers INTEGER NOT NULL, apis INTEGER NOT NULL,
                tokens_per_second REAL NOT NULL, waiting INTEGER NOT NULL);
        """)

    def close(self) -> None:
        with self._lock:
            self._db.close()

    def _one(self, sql: str, *args: Any) -> dict | None:
        with self._lock:
            row = self._db.execute(sql, args).fetchone()
        return dict(row) if row else None

    def _all(self, sql: str, *args: Any) -> list[dict]:
        with self._lock:
            return [dict(r) for r in self._db.execute(sql, args).fetchall()]

    def _run(self, sql: str, *args: Any) -> int:
        with self._lock:
            return self._db.execute(sql, args).rowcount

    # ----- donors -----

    def add_donor(self, body: dict, approved: bool) -> tuple[dict, str]:
        latitude, longitude = place(body.get("latitude"), body.get("longitude"), DONOR_GRID)
        token = new_token("uapd")
        donor_id = secrets.token_hex(8)
        self._run("""INSERT INTO donors (id, name, contact, country, place, latitude, longitude, on_map, status,
                     token_hash, created_at) VALUES (?,?,?,?,?,?,?,?,?,?,?)""",
                  donor_id, text(body.get("name"), "name", 80, needed=True), text(body.get("contact"), "contact", 200),
                  text(body.get("country"), "country", 80), text(body.get("place"), "place", 80), latitude, longitude,
                  int(bool(body.get("on_map", True))), "approved" if approved else "pending", hash_token(token), now_iso())
        return self.donor(donor_id), token

    def donor(self, donor_id: str) -> dict:
        row = self._one("SELECT * FROM donors WHERE id=?", donor_id)
        if not row:
            raise StoreError("not_found", "no such donor", 404)
        row.pop("token_hash")
        row["on_map"] = bool(row["on_map"])
        totals = self._one("""SELECT COALESCE(SUM(answers),0) AS answers, COALESCE(SUM(output_tokens),0) AS tokens
                              FROM given WHERE donor_id=?""", donor_id)
        day = self._one("SELECT answers, output_tokens AS tokens FROM given WHERE donor_id=? AND day=?", donor_id, today())
        row["given"] = totals
        row["given_today"] = day or {"answers": 0, "tokens": 0}
        return row

    def donor_by_token(self, token: str) -> dict | None:
        row = self._one("SELECT id FROM donors WHERE token_hash=?", hash_token(token))
        return self.donor(row["id"]) if row else None

    def donors(self) -> list[dict]:
        return [self.donor(r["id"]) for r in self._all("SELECT id FROM donors ORDER BY created_at DESC, id")]

    def change_donor(self, donor_id: str, body: dict) -> dict:
        old = self.donor(donor_id)
        latitude, longitude = old["latitude"], old["longitude"]
        if "latitude" in body or "longitude" in body:
            latitude, longitude = place(body.get("latitude"), body.get("longitude"), DONOR_GRID)
        self._run("UPDATE donors SET name=?, contact=?, country=?, place=?, latitude=?, longitude=?, on_map=? WHERE id=?",
                  text(body.get("name", old["name"]), "name", 80, needed=True),
                  text(body.get("contact", old["contact"]), "contact", 200),
                  text(body.get("country", old["country"]), "country", 80),
                  text(body.get("place", old["place"]), "place", 80), latitude, longitude,
                  int(bool(body.get("on_map", old["on_map"]))), donor_id)
        return self.donor(donor_id)

    def set_donor_status(self, donor_id: str, status: str) -> dict:
        if status not in STATUSES:
            raise StoreError("invalid_request", f"status is one of {', '.join(STATUSES)}")
        if status == "approved":
            self._run("UPDATE donors SET failed_checks=0 WHERE id=?", donor_id)
        if not self._run("UPDATE donors SET status=? WHERE id=?", status, donor_id):
            raise StoreError("not_found", "no such donor", 404)
        return self.donor(donor_id)

    def donor_seen(self, donor_id: str) -> None:
        self._run("UPDATE donors SET last_seen_at=? WHERE id=?", now_iso(), donor_id)

    def donor_checked(self, donor_id: str, passed: bool) -> int:
        """Count a check with a known question; the failures in a row."""
        if passed:
            self._run("UPDATE donors SET failed_checks=0 WHERE id=?", donor_id)
            return 0
        self._run("UPDATE donors SET failed_checks=failed_checks+1 WHERE id=?", donor_id)
        row = self._one("SELECT failed_checks FROM donors WHERE id=?", donor_id)
        return row["failed_checks"] if row else 0

    def delete_donor(self, donor_id: str) -> None:
        # The answers stay counted for the institutions, with nobody's name on them.
        self._run("UPDATE answers SET donor_id='' WHERE donor_id=?", donor_id)
        self._run("UPDATE reports SET donor_id='' WHERE donor_id=?", donor_id)
        if not self._run("DELETE FROM donors WHERE id=?", donor_id):
            raise StoreError("not_found", "no such donor", 404)

    # ----- invitations -----

    def add_invite(self, note: Any, uses: Any) -> dict:
        uses = number(uses, "uses", 1000) or 1
        code, invite_id = "UAP-INVITE-" + new_access_key()[4:], secrets.token_hex(6)
        self._run("INSERT INTO invites (code_hash, id, note, uses_left, created_at) VALUES (?,?,?,?,?)",
                  hash_token(code), invite_id, text(note, "note"), uses, now_iso())
        return {"id": invite_id, "code": code, "uses_left": uses}

    def invites(self) -> list[dict]:
        return self._all("SELECT id, note, uses_left, created_at FROM invites WHERE uses_left>0 ORDER BY created_at DESC, id")

    def delete_invite(self, invite_id: str) -> None:
        if not self._run("DELETE FROM invites WHERE id=?", invite_id):
            raise StoreError("not_found", "no such invitation", 404)

    def use_invite(self, code: Any) -> bool:
        code = text(code, "invite", 80).upper()
        return bool(code) and self._run("UPDATE invites SET uses_left=uses_left-1 WHERE code_hash=? AND uses_left>0",
                                        hash_token(code)) == 1

    # ----- institutions -----

    def add_institution(self, body: dict, approved: bool) -> dict:
        kind = body.get("kind") or "university"
        if kind not in INSTITUTION_KINDS:
            raise StoreError("invalid_request", f"kind is one of {', '.join(INSTITUTION_KINDS)}")
        latitude, longitude = place(body.get("latitude"), body.get("longitude"), INSTITUTION_GRID)
        institution_id = secrets.token_hex(8)
        # A question answered through a donor's API passes through that API's
        # provider too: open to a university, off for a school until its
        # administrator says otherwise.
        allow_api = bool(body.get("allow_api", kind == "university")) if approved else kind == "university"
        self._run("""INSERT INTO institutions (id, name, kind, contact, note, country, place, latitude, longitude, on_map,
                     status, daily_tokens, allow_api, system_prompt, created_at) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
                  institution_id, text(body.get("name"), "name", needed=True), kind,
                  text(body.get("contact"), "contact", 200, needed=not approved), text(body.get("note"), "note", 1000),
                  text(body.get("country"), "country", 80), text(body.get("place"), "place", 80), latitude, longitude,
                  int(bool(body.get("on_map", True))), "approved" if approved else "pending",
                  number(body.get("daily_tokens"), "daily_tokens") if approved else APPLICANT_DAILY_TOKENS, int(allow_api),
                  text(body.get("system_prompt"), "system_prompt", 2000) if approved else "", now_iso())
        return self.institution(institution_id)

    def institution(self, institution_id: str) -> dict:
        row = self._one("SELECT * FROM institutions WHERE id=?", institution_id)
        if not row:
            raise StoreError("not_found", "no such institution", 404)
        row["has_manager"] = bool(row.pop("token_hash"))
        row["on_map"], row["allow_api"] = bool(row["on_map"]), bool(row["allow_api"])
        row["keys"] = self._one("SELECT COUNT(*) AS n FROM access_keys WHERE institution_id=?", institution_id)["n"]
        row["today"] = self.received_today(institution_id)
        return row

    def institutions(self) -> list[dict]:
        return [self.institution(r["id"]) for r in self._all("SELECT id FROM institutions ORDER BY created_at DESC, id")]

    def change_institution(self, institution_id: str, body: dict, by_admin: bool) -> dict:
        old = self.institution(institution_id)
        latitude, longitude = old["latitude"], old["longitude"]
        if "latitude" in body or "longitude" in body:
            latitude, longitude = place(body.get("latitude"), body.get("longitude"), INSTITUTION_GRID)
        name, kind, daily = old["name"], old["kind"], old["daily_tokens"]
        if by_admin:                     # an institution does not raise its own allowance
            name = text(body.get("name", name), "name", needed=True)
            kind = body.get("kind", kind)
            if kind not in INSTITUTION_KINDS:
                raise StoreError("invalid_request", f"kind is one of {', '.join(INSTITUTION_KINDS)}")
            daily = number(body.get("daily_tokens", daily), "daily_tokens")
        self._run("""UPDATE institutions SET name=?, kind=?, contact=?, country=?, place=?, latitude=?, longitude=?,
                     on_map=?, daily_tokens=?, allow_api=?, system_prompt=? WHERE id=?""",
                  name, kind, text(body.get("contact", old["contact"]), "contact", 200),
                  text(body.get("country", old["country"]), "country", 80), text(body.get("place", old["place"]), "place", 80),
                  latitude, longitude, int(bool(body.get("on_map", old["on_map"]))), daily,
                  int(bool(body.get("allow_api", old["allow_api"]))),
                  text(body.get("system_prompt", old["system_prompt"]), "system_prompt", 2000), institution_id)
        return self.institution(institution_id)

    def set_institution_status(self, institution_id: str, status: str) -> dict:
        if status not in STATUSES:
            raise StoreError("invalid_request", f"status is one of {', '.join(STATUSES)}")
        if not self._run("UPDATE institutions SET status=? WHERE id=?", status, institution_id):
            raise StoreError("not_found", "no such institution", 404)
        return self.institution(institution_id)

    def new_manager_token(self, institution_id: str) -> str:
        """The institution's own management token; the one before stops working."""
        token = new_token("uapm")
        if not self._run("UPDATE institutions SET token_hash=? WHERE id=?", hash_token(token), institution_id):
            raise StoreError("not_found", "no such institution", 404)
        return token

    def institution_by_token(self, token: str) -> dict | None:
        row = self._one("SELECT id FROM institutions WHERE token_hash=?", hash_token(token))
        return self.institution(row["id"]) if row else None

    def delete_institution(self, institution_id: str) -> None:
        if not self._run("DELETE FROM institutions WHERE id=?", institution_id):
            raise StoreError("not_found", "no such institution", 404)

    # ----- access keys -----

    def add_keys(self, institution_id: str, label: Any, count: Any, daily_tokens: Any) -> list[dict]:
        self.institution(institution_id)
        label = text(label, "label", 80, needed=True)
        count = number(count, "count", 500) or 1
        daily = number(daily_tokens, "daily_tokens")
        made = []
        with self._lock:
            for n in range(count):
                key, key_id = new_access_key(), secrets.token_hex(8)
                name = label if count == 1 else f"{label} {n + 1}"
                self._run("INSERT INTO access_keys (id, institution_id, label, daily_tokens, key_hash, created_at) "
                          "VALUES (?,?,?,?,?,?)", key_id, institution_id, name, daily, hash_token(key), now_iso())
                made.append({"id": key_id, "label": name, "daily_tokens": daily, "key": key})
        return made

    def keys(self, institution_id: str) -> list[dict]:
        return self._all("""SELECT k.id, k.label, k.daily_tokens, k.created_at, k.last_used_at,
                                   COALESCE(r.answers,0) AS answers_today,
                                   COALESCE(r.input_tokens+r.output_tokens,0) AS tokens_today
                            FROM access_keys k LEFT JOIN received r ON r.key_id=k.id AND r.day=?
                            WHERE k.institution_id=? ORDER BY k.created_at DESC, k.rowid""", today(), institution_id)

    def delete_key(self, institution_id: str, key_id: str) -> None:
        if not self._run("DELETE FROM access_keys WHERE id=? AND institution_id=?", key_id, institution_id):
            raise StoreError("not_found", "no such access key", 404)

    def key_owner(self, key: str) -> dict | None:
        """The access key's row with its institution's, if both may ask."""
        row = self._one("""SELECT k.id AS key_id, k.label, k.daily_tokens AS key_daily_tokens, i.id AS institution_id,
                                  i.name AS institution, i.status, i.daily_tokens, i.allow_api, i.system_prompt
                           FROM access_keys k JOIN institutions i ON i.id=k.institution_id WHERE k.key_hash=?""",
                        hash_token(normal_key(key)))
        return row

    # ----- counting -----

    def received_today(self, institution_id: str, key_id: str | None = None) -> dict:
        sql = """SELECT COALESCE(SUM(answers),0) AS answers, COALESCE(SUM(input_tokens+output_tokens),0) AS tokens
                 FROM received WHERE day=? AND institution_id=?"""
        if key_id is None:
            return self._one(sql, today(), institution_id)
        return self._one(sql + " AND key_id=?", today(), institution_id, key_id)

    def received_by_day(self, institution_id: str, days: int = 30) -> list[dict]:
        since = time.strftime("%Y-%m-%d", time.gmtime(time.time() - days * 86400))
        return self._all("""SELECT day, SUM(answers) AS answers, SUM(input_tokens+output_tokens) AS tokens
                            FROM received WHERE institution_id=? AND day>? GROUP BY day ORDER BY day""", institution_id, since)

    def count_answer(self, answer_id: str, donor_id: str, owner: dict, model: str, kind: str,
                     input_tokens: int, output_tokens: int, milliseconds: int) -> None:
        day = today()
        with self._lock:
            self._run("INSERT INTO answers VALUES (?,?,?,?,?,?,?,?,?)", answer_id, time.time(), donor_id,
                      owner["institution_id"], owner["key_id"], model, kind, output_tokens, milliseconds)
            self._run("""INSERT INTO received VALUES (?,?,?,1,?,?) ON CONFLICT(day, institution_id, key_id) DO UPDATE SET
                         answers=answers+1, input_tokens=input_tokens+excluded.input_tokens,
                         output_tokens=output_tokens+excluded.output_tokens""",
                      day, owner["institution_id"], owner["key_id"], input_tokens, output_tokens)
            self._run("""INSERT INTO given VALUES (?,?,1,?,?) ON CONFLICT(day, donor_id) DO UPDATE SET
                         answers=answers+1, input_tokens=input_tokens+excluded.input_tokens,
                         output_tokens=output_tokens+excluded.output_tokens""", day, donor_id, input_tokens, output_tokens)
            self._run("UPDATE access_keys SET last_used_at=? WHERE id=?", now_iso(), owner["key_id"])

    def totals(self) -> dict:
        sql = """SELECT COALESCE(SUM(answers),0) AS answers, COALESCE(SUM(output_tokens),0) AS tokens FROM received"""
        return {"today": self._one(sql + " WHERE day=?", today()), "ever": self._one(sql)}

    # ----- reports about an answer -----

    def add_report(self, answer_id: Any, owner: dict, note: Any) -> dict:
        answer = self._one("SELECT * FROM answers WHERE id=? AND key_id=?", text(answer_id, "answer", 60), owner["key_id"])
        if not answer:
            raise StoreError("not_found", "no such answer of this access key", 404)
        report_id = secrets.token_hex(8)
        self._run("INSERT INTO reports (id, at, answer_id, donor_id, institution_id, model, note) VALUES (?,?,?,?,?,?,?)",
                  report_id, now_iso(), answer["id"], answer["donor_id"], answer["institution_id"], answer["model"],
                  text(note, "note", 2000))
        return {"id": report_id}

    def reports(self) -> list[dict]:
        return self._all("""SELECT r.*, d.name AS donor, i.name AS institution FROM reports r
                            LEFT JOIN donors d ON d.id=r.donor_id LEFT JOIN institutions i ON i.id=r.institution_id
                            WHERE r.closed=0 ORDER BY r.at DESC, r.id""")

    def close_report(self, report_id: str) -> None:
        if not self._run("UPDATE reports SET closed=1, note='' WHERE id=?", report_id):
            raise StoreError("not_found", "no such report", 404)

    # ----- the graph and the map -----

    def add_sample(self, computers: int, apis: int, tokens_per_second: float, waiting: int) -> None:
        now = int(time.time())
        with self._lock:
            self._run("INSERT OR REPLACE INTO samples VALUES (?,?,?,?,?)", now, computers, apis, tokens_per_second, waiting)
            self._run("DELETE FROM samples WHERE at<?", now - 8 * 86400)
            self._run("DELETE FROM answers WHERE at<?", now - 30 * 86400)

    def samples(self, seconds: int = 86400) -> list[dict]:
        return self._all("SELECT * FROM samples WHERE at>? ORDER BY at", int(time.time()) - seconds)

    def institutions_on_map(self) -> list[dict]:
        return self._all("""SELECT i.name, i.kind, i.country, i.latitude, i.longitude,
                                   COALESCE((SELECT SUM(answers) FROM received r WHERE r.institution_id=i.id AND r.day=?),0)
                                       AS answers_today
                            FROM institutions i WHERE i.status='approved' AND i.on_map=1 AND i.latitude IS NOT NULL
                            ORDER BY i.name, i.id""", today())

    def count_institutions(self) -> int:
        return self._one("SELECT COUNT(*) AS n FROM institutions WHERE status='approved'")["n"]
