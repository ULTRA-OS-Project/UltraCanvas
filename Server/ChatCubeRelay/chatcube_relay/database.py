"""The relay's database: a PostgreSQL server, or a file (SQLite).

`Settings.database` names it: a `postgresql://` URL, or a path. store.py and
migrations.py say everything in one SQL that both understand, with `?` for a
value, through the few calls of a sqlite3 connection they use - execute,
executemany, close -, so nothing above this module knows which one it is.

What differs is here: the names of the types, how a new row's number is asked
for, the version of the schema, and - because it is another program - a
PostgreSQL server that was restarted or cannot be reached.

The indexes are here too, apart from the numbered migrations: they change
nothing a relay reads or writes, only how long it takes, and are made at any
start that finds one missing - so a database keeps its schema version, and
an older relay still takes it."""

from __future__ import annotations

import functools
import re
import select
import sqlite3
import time
from typing import Any, Iterable, Sequence


class Unavailable(RuntimeError):
    """The database server cannot be reached, or went away in the middle."""


class Unstorable(ValueError):
    """What no PostgreSQL column takes: a text with a NUL character in it, a
    number of more than 64 bits."""


def is_postgres(database: str) -> bool:
    return database.startswith(("postgresql://", "postgres://"))


# ============================================================================
# INDEXES
# ============================================================================

# Beside each table's key and the indexes its migration made. Every one is
# there for a question asked while people wait, or for what goes away - by
# age, or with an ID: without it, each of these reads the whole table, which
# no one notices at a thousand IDs and everybody does at ten million.
INDEXES = (
    ("recovery_by_email", "recovery(lower(email))"),
    ("recovery_by_phone", "recovery(phone_digits)"),
    ("sessions_by_user", "sessions(user_id, device)"),
    ("sessions_by_expiry", "sessions(expires_at)"),
    ("links_by_recovery", "links(recovery_id)"),
    ("links_by_expiry", "links(expires_at)"),
    ("recoveries_by_user", "recoveries(user_id)"),
    ("recoveries_by_expiry", "recoveries(expires_at)"),
    ("codes_by_expiry", "codes(expires_at)"),
    ("sends_by_time", "sends(at)"),
    ("messages_by_sender", "messages(sender)"),
    ("messages_by_conversation", "messages(conversation)"),
    ("messages_by_age", "messages(created_at)"),
    ("blocks_by_blocked", "blocks(blocked)"),
    ("bans_by_user", "group_bans(user_id)"),
    ("groups_by_owner", "groups(owner)"),
    ("groups_public", "groups(group_id) WHERE public=1"),
    ("reports_by_reporter", "reports(reporter)"),
    ("users_suspended", "users(suspended_at) WHERE suspended_at IS NOT NULL"),
)

# The digits of a telephone number however it was typed ("+49 (151) 2345-678"),
# as an expression an index can hold.
PHONE_DIGITS = functools.reduce(lambda inner, c: f"replace({inner}, '{c}', '')", "+ ()-./", "phone")


def make_indexes(db) -> list[str]:
    """Makes the indexes that are not there; answers their names. On a table
    of millions the first time takes minutes, and the relay starts after."""
    made = []
    there = db.index_names()
    for name, on in INDEXES:
        if name not in there:
            db.execute(f"CREATE INDEX IF NOT EXISTS {name} ON {on.replace('phone_digits', PHONE_DIGITS)}")
            made.append(name)
    return made


# ============================================================================
# A FILE (SQLITE)
# ============================================================================

class Sqlite(sqlite3.Connection):
    """A sqlite3 connection, and the few things asked of either database."""

    kind = "sqlite"
    row_id = "rowid"

    def insert(self, sql: str, args: Sequence[Any]) -> int | None:
        """An INSERT that may do nothing (ON CONFLICT DO NOTHING): the number
        of the new row, None when there is none."""
        cur = self.execute(sql, args)
        return cur.lastrowid if cur.rowcount == 1 else None

    def index_names(self) -> set[str]:
        return {row[0] for row in self.execute("SELECT name FROM sqlite_master WHERE type='index'")}


def _open_file(path: str) -> Sqlite:
    db = sqlite3.connect(path, check_same_thread=False, isolation_level=None, factory=Sqlite)
    db.row_factory = sqlite3.Row
    db.execute("PRAGMA journal_mode=WAL")
    db.execute("PRAGMA foreign_keys=ON")
    return db


# ============================================================================
# A SERVER (POSTGRESQL)
# ============================================================================

class Row(dict):
    """A row by its columns' names, and by their numbers as sqlite3.Row."""

    def __getitem__(self, key):
        return list(self.values())[key] if isinstance(key, int) else super().__getitem__(key)

    def __iter__(self):             # `a, b = row` gives what is in it, as there
        return iter(self.values())


def _rows(cursor):
    names = [c.name for c in cursor.description or ()]
    return lambda values: Row(zip(names, values))


@functools.lru_cache(maxsize=1024)
def _statement(sql: str) -> str:
    """The relay's SQL as psycopg takes it: `%s` for a value."""
    return sql.replace("%", "%%").replace("?", "%s")


# The types of a table's columns. SQLite's INTEGER holds 64 bits.
_TYPES = (
    (re.compile(r"\bINTEGER PRIMARY KEY AUTOINCREMENT\b"), "BIGINT GENERATED BY DEFAULT AS IDENTITY PRIMARY KEY"),
    (re.compile(r"\bINTEGER\b"), "BIGINT"),
    (re.compile(r"\bBLOB\b"), "BYTEA"),
)

# These are read in the order their rows were made, which SQLite numbers by
# itself (rowid); here the number is a column of its own.
_IN_ORDER = ("devices", "group_members", "reports")

_LONGEST_WAIT = 60      # seconds for the server to be there when the relay starts: after a reboot both do


class Postgres:
    """One connection to a PostgreSQL server, with the calls of a sqlite3
    one. The caller holds its lock around each use, as for the file.

    A server that was restarted (an update of its package does that) has
    closed the connection: it is noticed before the next statement goes out,
    and another one is opened. One that goes away in the middle of a
    statement, or is not there, is Unavailable - whether that statement still
    happened nobody can say, so it is not sent again."""

    kind = "postgresql"
    row_id = "ctid"

    def __init__(self, url: str, wait: float = _LONGEST_WAIT) -> None:
        import psycopg                      # only a relay that uses it needs it
        self._psycopg = psycopg
        self._url = url
        self._db = None
        self._in_transaction = False
        until = time.monotonic() + wait
        while True:
            try:
                self._connect()
                return
            except Unavailable:
                if time.monotonic() >= until:
                    raise
                time.sleep(0.5)

    def _connect(self) -> None:
        try:
            self._db = self._psycopg.connect(self._url, autocommit=True, row_factory=_rows,
                                             application_name="chatcube-relay", connect_timeout=5,
                                             keepalives_idle=30, keepalives_interval=10, keepalives_count=3)
        except self._psycopg.OperationalError as e:
            self._db = None
            raise Unavailable(f"the database server does not answer: {e}") from e

    def _gone(self) -> bool:
        """Whether the server has closed the connection. It says next to
        nothing unasked, so when there is something to read it is asked."""
        db = self._db
        if db is None or db.closed:
            return True
        poll = select.poll()
        poll.register(db.fileno(), select.POLLIN)
        if not poll.poll(0):
            return False
        try:
            db.execute("SELECT 1")
        except self._psycopg.Error:
            return True
        return False

    def _run(self, what):
        if self._gone():
            self.close()
            if self._in_transaction:        # its first half is undone; the rest alone must not happen
                self._in_transaction = False
                raise Unavailable("the database server went away in the middle of a change")
            self._connect()
        try:
            return what(self._db)
        except self._psycopg.DataError as e:
            raise Unstorable(str(e)) from e
        except (self._psycopg.OperationalError, self._psycopg.InterfaceError) as e:
            if self._db is None or self._db.closed or self._db.broken:
                raise Unavailable(f"the database server went away: {e}") from e
            raise

    def execute(self, sql: str, args: Sequence[Any] = ()):
        if sql.startswith(("BEGIN", "COMMIT", "ROLLBACK")):
            begins = sql.startswith("BEGIN")
            if sql == "ROLLBACK":
                self._in_transaction = False        # undone already when the server went away
            cur = self._run(lambda db: db.execute("BEGIN" if begins else sql))
            self._in_transaction = begins
            return cur
        return self._run(lambda db: db.execute(_statement(sql), args) if args else db.execute(sql))

    def executemany(self, sql: str, rows: Iterable[Sequence[Any]]):
        rows = list(rows)

        def run(db):
            cur = db.cursor()
            cur.executemany(_statement(sql), rows)
            return cur
        return self._run(run)

    def insert(self, sql: str, args: Sequence[Any]) -> int | None:
        row = self.execute(sql + " RETURNING id", args).fetchone()
        return row["id"] if row else None

    def close(self) -> None:
        if self._db is not None:
            self._db.close()
            self._db = None

    def connection(self):
        """psycopg's own connection, for what only a server can do (transfer.py)."""
        return self._run(lambda db: db)

    # ---- the schema (migrations.py) ---------------------------------------------

    def index_names(self) -> set[str]:
        return {r["indexname"] for r in self.execute("SELECT indexname FROM pg_indexes "
                                                     "WHERE schemaname=current_schema()")}

    def tables(self) -> set[str]:
        return {r["table_name"] for r in self.execute("SELECT table_name FROM information_schema.tables "
                                                      "WHERE table_schema=current_schema()")}

    def columns(self, table: str) -> set[str]:
        return {r["column_name"] for r in self.execute(
            "SELECT column_name FROM information_schema.columns WHERE table_schema=current_schema() "
            "AND table_name=?", (table,))}

    def change(self, sql: str):
        """A statement that makes or changes a table, in this server's types."""
        for pattern, name in _TYPES:
            sql = pattern.sub(name, sql)
        return self.execute(sql)

    def number_rows(self) -> None:
        for table in _IN_ORDER:
            if "rowid" not in self.columns(table):
                self.execute(f"ALTER TABLE {table} ADD COLUMN rowid BIGINT GENERATED BY DEFAULT AS IDENTITY")


def open_database(database: str, wait: float = _LONGEST_WAIT):
    return Postgres(database, wait) if is_postgres(database) else _open_file(database)
