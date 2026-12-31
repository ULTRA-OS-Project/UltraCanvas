"""python -m chatcube_relay.transfer FILE URL - the relay's data from its file
(SQLite) into an empty database of a PostgreSQL server.

    python -m chatcube_relay.transfer relay.sqlite3 "postgresql:///chatcube_relay?host=/var/run/postgresql"

The file is only read - a copy is made of it first, and brought to this
relay's schema there -, so it stays what it was, for going back. Everything
goes over in one transaction: the server has all of it at the end, or, when
something goes wrong, none. Each row is read back and compared before that
transaction is closed.

Stop the relay first: what it takes in after the copy was made would stay
behind (deploy/to-postgres.sh does all of it, and starts it again).

A row that belongs to an ID which is not there any more - an old relay could
leave one - has no place in a database that checks this; how many were left
out is said. So is a NUL character in a text, which a server does not take
and which is taken out."""

from __future__ import annotations

import argparse
import sqlite3
import sys
import tempfile
import time
from pathlib import Path

from .database import Postgres, Unavailable, is_postgres, make_indexes
from .migrations import SchemaTooNew, migrate
from .store import Store


class Refused(RuntimeError):
    """Nothing was changed, and why."""


def _snapshot(path: str, folder: str) -> sqlite3.Connection:
    """The file as it is now, whole also while a relay writes to it, copied
    and at this relay's schema."""
    if not Path(path).is_file():
        raise Refused(f"there is no database at {path}")
    source = sqlite3.connect(f"{Path(path).resolve().as_uri()}?mode=ro", uri=True)
    copy = sqlite3.connect(str(Path(folder) / "copy.sqlite3"), isolation_level=None)
    try:
        source.backup(copy)
        if not copy.execute("SELECT 1 FROM sqlite_master WHERE name='users'").fetchone():
            raise Refused(f"{path} is not a relay's database")
        migrate(copy)
    except sqlite3.DatabaseError as e:
        raise Refused(f"{path} cannot be read: {e}") from e
    finally:
        source.close()
    return copy


class _Table:
    """One table's columns as both have them, and the rows to carry over."""

    def __init__(self, name: str, source: sqlite3.Connection, target: Postgres) -> None:
        self.name = name
        rows = target.execute(
            "SELECT column_name, data_type FROM information_schema.columns WHERE table_schema=current_schema() "
            "AND table_name=? ORDER BY ordinal_position", (name,)).fetchall()
        there = {row[1] for row in source.execute(f"PRAGMA table_info({name})")}
        self.columns = [(r["column_name"], r["data_type"]) for r in rows]
        lacking = {c for c, _ in self.columns if c != "rowid"} ^ there
        if lacking:
            raise Refused(f"the table {name} is not the same in both: {', '.join(sorted(lacking))}")
        self.names = ", ".join(c for c, _ in self.columns)
        # Rows whose ID is gone: refused by the server, so not offered to it.
        parents = [(fk[3], fk[2], fk[4]) for fk in source.execute(f"PRAGMA foreign_key_list({name})")]
        self.where = " AND ".join(f"{column} IN (SELECT {key or column} FROM {parent})"
                                  for column, parent, key in parents) or "1=1"
        self.nul = 0

    def value(self, value, kind: str):
        """SQLite keeps in a column whatever it was given; the server its type."""
        if value is None:
            return None
        if kind == "bigint":
            return int(value)
        if kind == "bytea":
            return value.encode() if isinstance(value, str) else bytes(value)
        text = value.decode("utf-8", "replace") if isinstance(value, bytes) else str(value)
        if "\0" in text:
            self.nul += 1
            text = text.replace("\0", "")
        return text

    def rows(self, source: sqlite3.Connection):
        kinds = [kind for _, kind in self.columns]
        for row in source.execute(f"SELECT {self.names} FROM {self.name} WHERE {self.where} ORDER BY rowid"):
            yield tuple(map(self.value, row, kinds))


def _sum(rows) -> tuple[int, int]:
    """How many, and a number that is the same for the same rows in any order."""
    count = total = 0
    for row in rows:
        count += 1
        total = (total + hash(row)) & 0xFFFFFFFFFFFFFFFF
    return count, total


def transfer(path: str, url: str, say=print) -> dict[str, int]:
    """Answers how many rows each table has now."""
    if not is_postgres(url):
        raise Refused(f"{url} is not a postgresql:// address")
    with tempfile.TemporaryDirectory(prefix="chatcube-relay-", dir=Path(path).resolve().parent) as folder:
        source = _snapshot(path, folder)
        try:
            store = Store(url, indexes=False)
        except Unavailable as e:
            raise Refused(str(e)) from e
        try:
            return _carry(source, store, say)
        finally:
            store.close()
            source.close()


def _carry(source: sqlite3.Connection, store: Store, say) -> dict[str, int]:
    target: Postgres = store._db
    names = [row[0] for row in source.execute(
        "SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY rowid")]
    # An ID before what belongs to it, and a group before its members.
    names.sort(key=lambda name: bool(source.execute(f"PRAGMA foreign_key_list({name})").fetchone()))
    tables = [_Table(name, source, target) for name in names]
    used = [t.name for t in tables if target.execute(f"SELECT 1 FROM {t.name} LIMIT 1").fetchone()]
    if used:
        raise Refused(f"the database is in use already: it has rows in {', '.join(used)}")
    counts: dict[str, int] = {}
    connection = target.connection()
    with connection.transaction():
        for table in tables:
            began = time.monotonic()
            total = source.execute(f"SELECT COUNT(*) FROM {table.name}").fetchone()[0]
            sent = [0, 0]

            def counted(rows):
                for row in rows:
                    sent[0] += 1
                    sent[1] = (sent[1] + hash(row)) & 0xFFFFFFFFFFFFFFFF
                    yield row
            with connection.cursor() as cursor:
                with cursor.copy(f"COPY {table.name} ({table.names}) FROM STDIN (FORMAT BINARY)") as copy:
                    copy.set_types([{"bigint": "int8"}.get(kind, kind) for _, kind in table.columns])
                    for row in counted(table.rows(source)):
                        copy.write_row(row)
            with connection.cursor(name="back", row_factory=tuple_rows) as back:
                back.itersize = 5000
                back.execute(f"SELECT {table.names} FROM {table.name}")
                if _sum(back) != tuple(sent):
                    raise RuntimeError(f"{table.name}: what the server has is not what was sent - nothing was kept")
            counts[table.name] = sent[0]
            notes = [f"{total - sent[0]} left out, whose ID is gone"] if total != sent[0] else []
            if table.nul:
                notes.append(f"NUL taken out of {table.nul} text(s)")
            if total:
                say(f"{table.name}: {sent[0]} rows, {time.monotonic() - began:.1f} s"
                    + (f" ({'; '.join(notes)})" if notes else ""))
            for column, _ in table.columns:         # the next new row's number
                sequence = connection.execute("SELECT pg_get_serial_sequence(%s, %s)",
                                              (table.name, column)).fetchone()[0]
                if sequence:
                    connection.execute(f"SELECT setval('{sequence}', COALESCE((SELECT MAX({column}) FROM "
                                       f"{table.name}), 0) + 1, false)")
    began = time.monotonic()
    make_indexes(target)
    target.execute("ANALYZE")
    say(f"indexes: {time.monotonic() - began:.1f} s")
    return counts


def tuple_rows(_cursor):
    return lambda values: tuple(bytes(v) if isinstance(v, memoryview) else v for v in values)


def main() -> int:
    parser = argparse.ArgumentParser(prog="python -m chatcube_relay.transfer",
                                     description="The relay's data from its file into a PostgreSQL database.")
    parser.add_argument("file", help="the relay's database file (CHATCUBE_RELAY_DB until now)")
    parser.add_argument("url", help="the empty database: postgresql://...")
    args = parser.parse_args()
    try:
        counts = transfer(args.file, args.url)
    except (Refused, SchemaTooNew) as e:
        print(f"transfer: {e}. Nothing was changed.", file=sys.stderr)
        return 1
    except Exception as e:                  # its transaction is undone: the database is empty still
        print(f"transfer: it did not work, and nothing was kept: {type(e).__name__}: {e}", file=sys.stderr)
        return 1
    print(f"transfer: {sum(counts.values())} rows of {len(counts)} tables are on the server, each compared")
    return 0


if __name__ == "__main__":
    sys.exit(main())
