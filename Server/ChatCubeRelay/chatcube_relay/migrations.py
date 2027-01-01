"""The relay database's schema, as numbered migrations.

The same steps make the schema in a file (SQLite) and on a PostgreSQL server
(database.py): they are written in SQLite's words, which database.py turns
into the server's. Ask for a table's columns with `_columns`, for the tables
with `_tables`, and use what both databases know.

The version a database is at is SQLite's `PRAGMA user_version`, or on a server
the one row of the table `relay_schema`. Opening one brings it to the newest version, a step at a time: each migration runs in a
transaction of its own that also records its number, so a step that fails
leaves the database as it was, at the version before. A database at a version
newer than this relay knows (written by a later relay) is refused rather than
used.

Relays before 1.2.0 did not record a version; such a database is recognised
by its tables (`baseline_version`): `users` alone is version 1 (relay 1.0),
`recovery` without the verified columns version 2 (relay 1.1).

To change the schema, append a migration - never edit one that has shipped:
a relay that ran it will not run it again.
"""

from __future__ import annotations

import sqlite3
from dataclasses import dataclass
from typing import Callable

from .database import Postgres


@dataclass(frozen=True)
class Migration:
    version: int
    title: str
    apply: Callable[[sqlite3.Connection], None]


def _run(db: sqlite3.Connection, statements: str) -> None:
    # One statement at a time: executescript() would commit the transaction
    # the migration runs in.
    for statement in statements.split(";"):
        if statement.strip():
            db.execute(statement)


class _Server:
    """A PostgreSQL server as a migration sees it."""

    def __init__(self, db: Postgres) -> None:
        self.execute, self.columns, self.tables = db.change, db.columns, db.tables


def _columns(db: sqlite3.Connection, table: str) -> set[str]:
    if isinstance(db, _Server):
        return db.columns(table)
    return {row[1] for row in db.execute(f"PRAGMA table_info({table})")}


def _tables(db: sqlite3.Connection) -> set[str]:
    if isinstance(db, (Postgres, _Server)):
        return db.tables()
    return {row[0] for row in db.execute("SELECT name FROM sqlite_master WHERE type='table'")}


def _v1_accounts_and_messages(db: sqlite3.Connection) -> None:
    _run(db, """
CREATE TABLE IF NOT EXISTS users (
    user_id      TEXT PRIMARY KEY,
    public_key   BLOB NOT NULL,
    display_name TEXT NOT NULL,
    created_at   INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS sessions (
    token_hash TEXT PRIMARY KEY,
    user_id    TEXT NOT NULL REFERENCES users(user_id),
    expires_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS contacts (
    owner      TEXT NOT NULL,
    contact    TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    PRIMARY KEY (owner, contact)
);
CREATE INDEX IF NOT EXISTS contacts_by_contact ON contacts(contact);
CREATE TABLE IF NOT EXISTS groups (
    group_id   TEXT PRIMARY KEY,
    title      TEXT NOT NULL,
    owner      TEXT NOT NULL,
    created_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS group_members (
    group_id TEXT NOT NULL REFERENCES groups(group_id),
    user_id  TEXT NOT NULL,
    PRIMARY KEY (group_id, user_id)
);
CREATE INDEX IF NOT EXISTS members_by_user ON group_members(user_id);
CREATE TABLE IF NOT EXISTS messages (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    recipient    TEXT NOT NULL,
    sender       TEXT NOT NULL,
    message_id   TEXT NOT NULL,
    conversation TEXT NOT NULL,
    envelope     TEXT NOT NULL,
    created_at   INTEGER NOT NULL,
    UNIQUE (recipient, message_id)
);
CREATE INDEX IF NOT EXISTS messages_by_recipient ON messages(recipient, id)
""")


def _v2_recovery_contacts(db: sqlite3.Connection) -> None:
    # What a user gave to recover the account with: theirs alone, never part
    # of what anyone else is told about them.
    _run(db, """
CREATE TABLE IF NOT EXISTS recovery (
    user_id    TEXT PRIMARY KEY REFERENCES users(user_id),
    email      TEXT NOT NULL DEFAULT '',
    phone      TEXT NOT NULL DEFAULT '',
    updated_at INTEGER NOT NULL
)
""")


def _v3_confirmation_and_recovery(db: sqlite3.Connection) -> None:
    # Whether the e-mail address and the phone number are confirmed: the
    # address by the link e-mailed to it, the phone by the code sent to it.
    # Everyone's starts unconfirmed - including what relay 1.1 kept.
    present = _columns(db, "recovery")
    for column in ("email_verified", "phone_verified"):
        if column not in present:
            db.execute(f"ALTER TABLE recovery ADD COLUMN {column} INTEGER NOT NULL DEFAULT 0")
    # A recovery under way had another shape on the branch that preceded this
    # release; it is short-lived, so it is simply made afresh.
    if "recoveries" in _tables(db) and "poll_digest" not in _columns(db, "recoveries"):
        db.execute("DROP TABLE recoveries")
    _run(db, """
CREATE TABLE IF NOT EXISTS codes (
    key        TEXT PRIMARY KEY,
    digest     TEXT NOT NULL,
    expires_at INTEGER NOT NULL,
    attempts   INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE IF NOT EXISTS links (
    token_digest TEXT PRIMARY KEY,
    purpose      TEXT NOT NULL,
    user_id      TEXT NOT NULL,
    email        TEXT NOT NULL,
    recovery_id  TEXT,
    expires_at   INTEGER NOT NULL,
    used_at      INTEGER
);
CREATE INDEX IF NOT EXISTS links_by_user ON links(user_id, purpose);
CREATE TABLE IF NOT EXISTS escrow (
    user_id    TEXT PRIMARY KEY REFERENCES users(user_id),
    nonce      BLOB NOT NULL,
    sealed     BLOB NOT NULL,
    updated_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS recoveries (
    recovery_id    TEXT PRIMARY KEY,
    user_id        TEXT,
    poll_digest    TEXT NOT NULL,
    approved_at    INTEGER,
    expires_at     INTEGER NOT NULL,
    requested_from TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS sends (
    key TEXT NOT NULL,
    at  INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS sends_by_key ON sends(key, at)
""")


def _v4_public_groups(db: sqlite3.Connection) -> None:
    # A group anyone signed in may find and join (relay 1.5); everyone's
    # starts private, with no description. Whom its owner blocked, who may
    # not join again nor be added by another member.
    present = _columns(db, "groups")
    if "public" not in present:
        db.execute("ALTER TABLE groups ADD COLUMN public INTEGER NOT NULL DEFAULT 0")
    if "description" not in present:
        db.execute("ALTER TABLE groups ADD COLUMN description TEXT NOT NULL DEFAULT ''")
    _run(db, """
CREATE TABLE IF NOT EXISTS group_bans (
    group_id TEXT NOT NULL,
    user_id  TEXT NOT NULL,
    PRIMARY KEY (group_id, user_id)
)
""")


def _v5_group_revisions(db: sqlite3.Connection) -> None:
    # A group's revision (relay 1.6): one more with every change, so a client
    # tells an older record of the group from a newer one - its pushes and
    # its own requests' replies arrive on two connections, in no set order.
    # An existing group starts at 1, as a new one does.
    if "revision" not in _columns(db, "groups"):
        db.execute("ALTER TABLE groups ADD COLUMN revision INTEGER NOT NULL DEFAULT 1")


def _v6_last_seen(db: sqlite3.Connection) -> None:
    # When each user was last online (relay 1.7; 0 = not known yet: every
    # existing user, until their next connection), and whether the others
    # are told - which the user may turn off, and then none is kept.
    present = _columns(db, "users")
    if "last_seen" not in present:
        db.execute("ALTER TABLE users ADD COLUMN last_seen INTEGER NOT NULL DEFAULT 0")
    if "share_last_seen" not in present:
        db.execute("ALTER TABLE users ADD COLUMN share_last_seen INTEGER NOT NULL DEFAULT 1")


def _v7_requests_blocks_and_signed_groups(db: sqlite3.Connection) -> None:
    # Whoever is on someone's list now stays an accepted contact. `requests`
    # is set at the login of a client that asks its owner first; for the
    # others an add works both ways, as it did.
    if "requests" not in _columns(db, "users"):
        db.execute("ALTER TABLE users ADD COLUMN requests INTEGER NOT NULL DEFAULT 0")
    if "accepted" not in _columns(db, "contacts"):
        db.execute("ALTER TABLE contacts ADD COLUMN accepted INTEGER NOT NULL DEFAULT 1")
    # A group's log of signed changes: how far it is, the last entry's hash
    # and the members it names. 0: a group from before there were logs.
    columns = _columns(db, "groups")
    if "log_seq" not in columns:
        db.execute("ALTER TABLE groups ADD COLUMN log_seq INTEGER NOT NULL DEFAULT 0")
    if "log_head" not in columns:
        db.execute("ALTER TABLE groups ADD COLUMN log_head TEXT NOT NULL DEFAULT ''")
    if "log_members" not in columns:
        db.execute("ALTER TABLE groups ADD COLUMN log_members TEXT NOT NULL DEFAULT ''")
    _run(db, """
CREATE TABLE IF NOT EXISTS blocks (
    owner      TEXT NOT NULL,
    blocked    TEXT NOT NULL,
    created_at INTEGER NOT NULL,
    PRIMARY KEY (owner, blocked)
);
CREATE TABLE IF NOT EXISTS group_log (
    group_id TEXT NOT NULL,
    seq      INTEGER NOT NULL,
    entry    TEXT NOT NULL,
    PRIMARY KEY (group_id, seq)
)""")


def _v8_prekeys(db: sqlite3.Connection) -> None:
    # The public keys others begin a session with (DirectRatchet.h), signed
    # by their owner; the JSON as it was sent. One row a user: the newest.
    _run(db, """
CREATE TABLE IF NOT EXISTS prekeys (
    user_id    TEXT PRIMARY KEY REFERENCES users(user_id),
    prekeys    TEXT NOT NULL,
    updated_at INTEGER NOT NULL
)""")


def _v9_device_lists(db: sqlite3.Connection) -> None:
    # The devices of an ID (devices.py): the log its entries are kept in, how
    # far it is and its last entry's hash, and each device it ever named -
    # its key, whether it is the main one, since when, and until when.
    columns = _columns(db, "users")
    if "device_seq" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN device_seq INTEGER NOT NULL DEFAULT 0")
    if "device_head" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN device_head TEXT NOT NULL DEFAULT ''")
    _run(db, """
CREATE TABLE IF NOT EXISTS device_log (
    user_id TEXT NOT NULL,
    seq     INTEGER NOT NULL,
    entry   TEXT NOT NULL,
    PRIMARY KEY (user_id, seq)
);
CREATE TABLE IF NOT EXISTS devices (
    user_id    TEXT NOT NULL,
    device     TEXT NOT NULL,
    public_key TEXT NOT NULL,
    main       INTEGER NOT NULL DEFAULT 0,
    added_at   INTEGER NOT NULL,
    removed_at INTEGER,
    PRIMARY KEY (user_id, device)
)""")


def _v10_per_device(db: sqlite3.Connection) -> None:
    # Signing in, the queue and the keys for new sessions belong to a device
    # of an ID, not to the ID (devices.py). Nothing from before carries over
    # but the queue: who was signed in signs in again as a device, and the
    # keys others begin a session with are published again, signed by one.
    db.execute("DELETE FROM sessions")
    if "device" not in _columns(db, "sessions"):
        db.execute("ALTER TABLE sessions ADD COLUMN device TEXT NOT NULL DEFAULT ''")
    _run(db, """
DROP TABLE IF EXISTS prekeys;
CREATE TABLE prekeys (
    user_id    TEXT NOT NULL REFERENCES users(user_id),
    device     TEXT NOT NULL,
    prekeys    TEXT NOT NULL,
    updated_at INTEGER NOT NULL,
    PRIMARY KEY (user_id, device)
)""")
    # A copy waits for one device. What waited before ('' as its device) is
    # the main device's, whichever that is when it asks.
    if "device" not in _columns(db, "messages"):
        _run(db, """
CREATE TABLE messages_by_device (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    recipient    TEXT NOT NULL,
    device       TEXT NOT NULL DEFAULT '',
    sender       TEXT NOT NULL,
    message_id   TEXT NOT NULL,
    conversation TEXT NOT NULL,
    envelope     TEXT NOT NULL,
    created_at   INTEGER NOT NULL,
    UNIQUE (recipient, device, message_id)
);
INSERT INTO messages_by_device(id, recipient, sender, message_id, conversation, envelope, created_at)
    SELECT id, recipient, sender, message_id, conversation, envelope, created_at FROM messages;
DROP TABLE messages;
ALTER TABLE messages_by_device RENAME TO messages;
CREATE INDEX IF NOT EXISTS messages_by_recipient ON messages(recipient, device, id)""")


def _v11_device_names(db: sqlite3.Connection) -> None:
    # What the owner sees of each device (GET /v1/devices): the name they
    # gave it, and when it was last connected. Nobody else is shown either.
    columns = _columns(db, "devices")
    if "name" not in columns:
        db.execute("ALTER TABLE devices ADD COLUMN name TEXT NOT NULL DEFAULT ''")
    if "last_seen" not in columns:
        db.execute("ALTER TABLE devices ADD COLUMN last_seen INTEGER NOT NULL DEFAULT 0")


def _v12_logouts(db: sqlite3.Connection) -> None:
    # The emergency logout: a device the relay lets in no more, since when and
    # asked by which other device. And what a link e-mailed for it is about -
    # which device, asked by which - beside the links recovery already has.
    columns = _columns(db, "devices")
    if "logged_out_at" not in columns:
        db.execute("ALTER TABLE devices ADD COLUMN logged_out_at INTEGER")
    if "logged_out_by" not in columns:
        db.execute("ALTER TABLE devices ADD COLUMN logged_out_by TEXT NOT NULL DEFAULT ''")
    if "detail" not in _columns(db, "links"):
        db.execute("ALTER TABLE links ADD COLUMN detail TEXT NOT NULL DEFAULT ''")


def _v13_logout_authenticators(db: sqlite3.Connection) -> None:
    # The authenticator whose code confirms an emergency logout, for an owner
    # who chose that over the e-mailed link: its secret, sealed with the
    # relay's recovery key as the recovery copy is, and the half minute of
    # the last code taken - a code is good once.
    db.execute("""
CREATE TABLE IF NOT EXISTS authenticators (
    user_id    TEXT PRIMARY KEY,
    nonce      BLOB NOT NULL,
    sealed     BLOB NOT NULL,
    last_step  INTEGER NOT NULL DEFAULT 0,
    created_at INTEGER NOT NULL
)""")


def _v14_phone_code_failed(db: sqlite3.Connection) -> None:
    # Whether the last code for the phone number could not be sent. Kept, so
    # that the owner is told whenever they look, not only at the moment.
    if "phone_code_failed" not in _columns(db, "recovery"):
        db.execute("ALTER TABLE recovery ADD COLUMN phone_code_failed INTEGER NOT NULL DEFAULT 0")


def _v15_email_link_failed(db: sqlite3.Connection) -> None:
    # The same for the link that confirms the e-mail address.
    if "email_link_failed" not in _columns(db, "recovery"):
        db.execute("ALTER TABLE recovery ADD COLUMN email_link_failed INTEGER NOT NULL DEFAULT 0")


def _v16_recovery_with_the_key(db: sqlite3.Connection) -> None:
    # A recovery asked for by a computer that has the ID's key and showed it:
    # it is given leave to be the main device, and no key.
    if "by_key" not in _columns(db, "recoveries"):
        db.execute("ALTER TABLE recoveries ADD COLUMN by_key INTEGER NOT NULL DEFAULT 0")


def _v17_terms_deletions_and_reports(db: sqlite3.Connection) -> None:
    # Which version of the terms of service an ID's owner accepted, and when;
    # an ID the operator blocked, with the reason its owner is told.
    columns = _columns(db, "users")
    if "terms" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN terms TEXT NOT NULL DEFAULT ''")
    if "terms_at" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN terms_at INTEGER NOT NULL DEFAULT 0")
    if "suspended_at" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN suspended_at INTEGER")
    if "suspended_why" not in columns:
        db.execute("ALTER TABLE users ADD COLUMN suspended_why TEXT NOT NULL DEFAULT ''")
    # A public group that is not offered any more: 'unlisted' when its owner
    # deleted their ID (nobody could moderate who joins), 'closed' when the
    # operator closed it (nothing is sent in it either).
    columns = _columns(db, "groups")
    if "state" not in columns:
        db.execute("ALTER TABLE groups ADD COLUMN state TEXT NOT NULL DEFAULT ''")
    if "closed_why" not in columns:
        db.execute("ALTER TABLE groups ADD COLUMN closed_why TEXT NOT NULL DEFAULT ''")
    # An ID that was deleted: only that it was, and what its key signed to
    # have it so - which its other devices check before they forget it. The
    # reports are what users told the operator, each with the messages the
    # reporter chose to show.
    _run(db, """
CREATE TABLE IF NOT EXISTS deleted_ids (
    user_id    TEXT PRIMARY KEY,
    deleted_at INTEGER NOT NULL,
    nonce      TEXT NOT NULL DEFAULT '',
    signature  TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS reports (
    report_id   TEXT PRIMARY KEY,
    created_at  INTEGER NOT NULL,
    reporter    TEXT NOT NULL,
    reported    TEXT NOT NULL,
    group_id    TEXT NOT NULL,
    reason      TEXT NOT NULL,
    note        TEXT NOT NULL,
    messages    TEXT NOT NULL,
    decision    TEXT NOT NULL DEFAULT '',
    decided_at  INTEGER,
    decided_why TEXT NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS reports_by_reported ON reports(reported)""")


def _v18_plans_and_phone_recovery(db: sqlite3.Connection) -> None:
    # The paid plan an ID's owner showed a pass for (plans.py): which account
    # pays - one account vouches for one ID - and until when. And a recovery
    # by the link texted to the phone: which way it was asked for, from when
    # the ID is handed over, and whether its owner stopped it.
    _run(db, """
CREATE TABLE IF NOT EXISTS plans (
    user_id    TEXT PRIMARY KEY REFERENCES users(user_id),
    account    TEXT NOT NULL UNIQUE,
    paid_until INTEGER NOT NULL,
    checked_at INTEGER NOT NULL
)""")
    columns = _columns(db, "recoveries")
    if "channel" not in columns:
        db.execute("ALTER TABLE recoveries ADD COLUMN channel TEXT NOT NULL DEFAULT 'email'")
    if "release_at" not in columns:
        db.execute("ALTER TABLE recoveries ADD COLUMN release_at INTEGER")
    if "cancelled_at" not in columns:
        db.execute("ALTER TABLE recoveries ADD COLUMN cancelled_at INTEGER")


MIGRATIONS: list[Migration] = [
    Migration(1, "accounts, contacts, groups and the offline queue (relay 1.0)", _v1_accounts_and_messages),
    Migration(2, "the owner's e-mail address and phone number (relay 1.1)", _v2_recovery_contacts),
    Migration(3, "confirming them, account recovery by e-mail link (relay 1.2)", _v3_confirmation_and_recovery),
    Migration(4, "public groups, a group's description, the owner's blocks (relay 1.5)", _v4_public_groups),
    Migration(5, "a revision on every group, one more with each change (relay 1.6)", _v5_group_revisions),
    Migration(6, "when a user was last online, and whether others are told (relay 1.7)", _v6_last_seen),
    Migration(7, "contact requests, blocks, groups' signed member lists (relay 1.8)",
              _v7_requests_blocks_and_signed_groups),
    Migration(8, "the keys others begin a session with (relay 1.9)", _v8_prekeys),
    Migration(9, "the devices of an ID, in a list the ID signs (relay 1.10)", _v9_device_lists),
    Migration(10, "sign-ins, the queue and the keys for new sessions per device (relay 1.11)", _v10_per_device),
    Migration(11, "a device's name and when it was last online, for its owner (relay 1.12)", _v11_device_names),
    Migration(12, "a device logged out by its owner; what an e-mailed link is about (relay 1.13)", _v12_logouts),
    Migration(13, "the authenticator whose code confirms a logout (relay 1.14)", _v13_logout_authenticators),
    Migration(14, "whether the phone number's code could not be sent (relay 1.16)", _v14_phone_code_failed),
    Migration(15, "whether the e-mail address's link could not be sent (relay 1.16)", _v15_email_link_failed),
    Migration(16, "a recovery by a computer that has the ID's key (relay 1.17)", _v16_recovery_with_the_key),
    Migration(17, "the accepted terms, deleted and blocked IDs, reports (relay 1.18)",
              _v17_terms_deletions_and_reports),
    Migration(18, "the paid plan of an ID; a recovery by the link texted to the phone (relay 1.19)",
              _v18_plans_and_phone_recovery),
]
LATEST = MIGRATIONS[-1].version


class SchemaTooNew(RuntimeError):
    """The database was written by a relay newer than this one."""


def current_version(db: sqlite3.Connection) -> int:
    if isinstance(db, Postgres):
        row = db.execute("SELECT version FROM relay_schema").fetchone()
        return int(row["version"]) if row else 0
    return int(db.execute("PRAGMA user_version").fetchone()[0])


def _set_version(db: sqlite3.Connection, version: int) -> None:
    if isinstance(db, Postgres):
        db.execute("DELETE FROM relay_schema")
        db.execute("INSERT INTO relay_schema(version) VALUES (?)", (version,))
    else:
        db.execute(f"PRAGMA user_version = {version}")


def baseline_version(db: sqlite3.Connection) -> int:
    """The version of a database from before versions were recorded."""
    tables = _tables(db)
    if "users" not in tables:
        return 0                            # new
    if "recovery" not in tables:
        return 1                            # relay 1.0
    return 2                                # relay 1.1 (verified columns, if any, are 3's to add)


def migrate(db: sqlite3.Connection) -> list[int]:
    """Brings `db` (opened with isolation_level=None, or a server's) to
    LATEST. Answers the versions applied, oldest first."""
    server = isinstance(db, Postgres)
    if server:
        db.execute("CREATE TABLE IF NOT EXISTS relay_schema (version BIGINT NOT NULL)")
    version = current_version(db)
    if version == 0 and not server:         # (a server's always had one)
        version = baseline_version(db)
        if version:
            _set_version(db, version)
    if version > LATEST:
        raise SchemaTooNew(f"the database is at schema version {version}; this relay knows up to {LATEST} - "
                           "run the relay that wrote it, or a newer one")
    applied: list[int] = []
    for migration in MIGRATIONS:
        if migration.version <= version:
            continue
        db.execute("BEGIN IMMEDIATE")
        try:
            if server:                      # one program at a time: the relay, or moderate.py beside it
                db.execute("LOCK TABLE relay_schema")
                if current_version(db) >= migration.version:
                    db.execute("COMMIT")
                    continue
            migration.apply(_Server(db) if server else db)
            _set_version(db, migration.version)
            db.execute("COMMIT")
        except BaseException:
            db.execute("ROLLBACK")
            raise
        applied.append(migration.version)
    return applied
