# Server/ChatCubeRelay/tests/test_postgres.py
# The relay on a PostgreSQL server: what the server has of its own - the
# schema, a connection that breaks -, and the move of a relay's data from its
# file (transfer.py). That the relay does the same on either is what the other
# tests say, run on the server (conftest.py).
# Version: 0.1.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
import sqlite3
import time

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import database, migrations, transfer
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.database import INDEXES, Unavailable, Unstorable, open_database
from chatcube_relay.migrations import LATEST, Migration, SchemaTooNew, current_version
from chatcube_relay.store import Report, Store

GOLD = "a" * 32
LEAD = "b" * 32


def shape(db, table: str) -> list[tuple[str, str]]:
    """A table's columns and their types, in one set of words."""
    if db.kind == "sqlite":
        words = {"INTEGER": "bigint", "BLOB": "bytea", "TEXT": "text"}
        return sorted((r["name"], words[r["type"]]) for r in db.execute(f"PRAGMA table_info({table})"))
    return sorted((r["column_name"], r["data_type"]) for r in db.execute(
        "SELECT column_name, data_type FROM information_schema.columns WHERE table_schema=current_schema() "
        "AND table_name=?", (table,)) if r["column_name"] != "rowid")


# ---- the schema ----------------------------------------------------------------------------

@pytest.mark.file_too
def test_both_databases_have_the_same_schema(server, tmp_path):
    here, there = open_database(str(tmp_path / "relay.sqlite3")), open_database(server.url("one"))
    assert migrations.migrate(here) == migrations.migrate(there) == list(range(1, LATEST + 1))
    tables = migrations._tables(here) - {"sqlite_sequence"}
    assert tables == migrations._tables(there) - {"relay_schema"} and len(tables) > 15
    for table in tables:
        assert shape(here, table) == shape(there, table), table
    here.close()
    there.close()


def test_a_server_is_brought_along_once_and_keeps_its_data(server):
    url = server.url("again")
    store = Store(url)
    assert store.migrations_applied == list(range(1, LATEST + 1)) and store.kind == "postgresql"
    assert {name for name, _ in INDEXES} == set(store.indexes_made)
    assert store.add_user(GOLD, bytes(range(32)), "Zoë") and not store.add_user(GOLD, bytes(32), "Somebody else")
    store.close()
    store = Store(url)
    assert store.migrations_applied == [] and store.indexes_made == []
    assert store.get_user(GOLD).display_name == "Zoë" and store.get_user(GOLD).public_key == bytes(range(32))
    store.close()


def test_a_server_from_a_newer_relay_is_refused(server):
    url = server.url("newer")
    Store(url).close()
    db = open_database(url)
    db.execute("UPDATE relay_schema SET version=?", (LATEST + 1,))
    db.close()
    with pytest.raises(SchemaTooNew):
        Store(url)


def test_a_failing_step_leaves_the_server_as_it_was(server, monkeypatch):
    url = server.url("half")
    Store(url).close()

    def half(db):
        db.execute("CREATE TABLE half_made (x INTEGER)")
        db.execute("INSERT INTO nowhere VALUES (1)")
    monkeypatch.setattr(migrations, "MIGRATIONS", migrations.MIGRATIONS + [Migration(LATEST + 1, "half", half)])
    monkeypatch.setattr(migrations, "LATEST", LATEST + 1)
    with pytest.raises(Exception, match="nowhere"):
        Store(url)
    db = open_database(url)
    assert current_version(db) == LATEST and "half_made" not in db.tables()
    db.close()


def test_a_row_reads_the_same_from_either(server, tmp_path):
    for db in (open_database(str(tmp_path / "relay.sqlite3")), open_database(server.url("rows"))):
        migrations.migrate(db)
        db.execute("INSERT INTO blocks(owner, blocked, created_at) VALUES ('a', '50% ?', 7)")
        row = db.execute("SELECT owner, blocked, created_at AS at FROM blocks WHERE owner LIKE ?", ("%a%",)).fetchone()
        owner, blocked, at = row
        assert (owner, blocked, at) == tuple(row) == ("a", "50% ?", 7) == (row[0], row["blocked"], row[-1])
        assert dict(row) == {"owner": "a", "blocked": "50% ?", "at": 7} and list(row.keys())[2] == "at"
        db.close()


# ---- a server that is restarted ------------------------------------------------------------

def cut(server, store) -> None:
    """What a restart of the server does to the relay's connection."""
    pid = store._db.execute("SELECT pg_backend_pid() AS pid").fetchone()["pid"]
    server.admin.execute("SELECT pg_terminate_backend(%s)", (pid,))
    time.sleep(0.2)


def test_a_connection_the_server_closed_is_opened_again(server):
    store = Store(server.url("cut"))
    store.add_user(GOLD, bytes(32), "Goldie")
    cut(server, store)
    store.set_display_name(GOLD, "Goldie again")            # (a write: it goes once, not twice, not never)
    cut(server, store)
    assert store.get_user(GOLD).display_name == "Goldie again"
    store.close()


def test_a_change_cut_in_the_middle_does_not_happen_by_halves(server):
    store = Store(server.url("middle"))
    store.add_user(GOLD, bytes(32), "Goldie")
    store._db.execute("BEGIN")
    store._db.execute("UPDATE users SET display_name='Half'")
    cut(server, store)
    with pytest.raises(Unavailable):
        store._db.execute("UPDATE users SET terms='half'")
    store._db.execute("ROLLBACK")                            # as every change in store.py does then
    assert store.get_user(GOLD).display_name == "Goldie" and store.accepted_terms(GOLD) == ""
    store.close()


def test_a_server_that_does_not_answer_is_said_so(server, monkeypatch):
    with pytest.raises(Unavailable):
        database.Postgres("postgresql://nobody@127.0.0.1:9/none", wait=0)
    with TestClient(create_app(Settings(database=server.url("away")))) as client:
        assert client.get("/healthz").json()["database"] == "postgresql"

        def away(*_):
            raise Unavailable("the database server does not answer")
        monkeypatch.setattr(client.app.state.store._db, "execute", away)
        answer = client.post("/v1/login/challenge", json={"user_id": GOLD})
        assert answer.status_code == 503 and answer.json()["error"] == "unavailable"
        monkeypatch.undo()


def test_a_text_no_server_takes_is_refused_and_nothing_else_breaks(server):
    store = Store(server.url("nul"))
    with pytest.raises(Unstorable):
        store.add_user(GOLD, bytes(32), "Go\0ld")
    assert store.add_user(GOLD, bytes(32), "Gold")
    store.close()


def test_there_is_room_for_many_and_old_things_go_in_steps(server):
    """More than one step of what the housekeeping deletes at a time."""
    store = Store(server.url("steps"))
    long_ago = int(time.time()) - 40 * 24 * 3600
    store._db.executemany("INSERT INTO messages(recipient, device, sender, message_id, conversation, envelope, "
                          "created_at) VALUES (?,?,?,?,?,?,?)",
                          [(GOLD, "", LEAD, f"m{i}", LEAD, "{}", long_ago) for i in range(store.STEP * 2 + 5)])
    store.enqueue(GOLD, "", LEAD, "new", LEAD, "{}")
    assert store.expire(30 * 24 * 3600) == store.STEP * 2 + 5
    assert [m["message_id"] for m in store.pending(GOLD, "", False, 0)] == ["new"]
    store.close()


# ---- the move from the file ----------------------------------------------------------------

def filled(path: str) -> Store:
    store = Store(path)
    for i, (user, name) in enumerate(((GOLD, "Gölda 🙂"), (LEAD, "Lead"))):
        store.add_user(user, bytes([i]) * 32, name)
    store.set_contacts(GOLD, "Gold@Example.org", "+49 (151) 2345-678")
    store.mark_verified(GOLD, "email")
    store.mark_verified(GOLD, "phone")
    store.put_escrow(GOLD, b"\x00\x01nonce", b"\xff\x00sealed")
    store.add_contact(GOLD, LEAD)
    store.add_session("token", GOLD, "", 3600)
    store.add_report(Report("r1", 5, GOLD, LEAD, "", "spam", "a note", [{"text": "hé"}]))
    group = store.create_group(LEAD, "Metals", [GOLD])
    for i in range(3):
        store.enqueue(GOLD, "", LEAD, f"m{i}", "group:" + group.group_id, '{"n":%d}' % i)
    store.acknowledge(GOLD, "", False, [3])                  # the highest number given is not there any more
    # In the order they were added, whatever their names.
    store._db.executemany("INSERT INTO devices(user_id, device, public_key, added_at) VALUES (?,?,?,?)",
                          [(GOLD, d, "k", 1) for d in ("zinc", "iron", "tin")])
    return store


def everything(db) -> dict[str, list]:
    tables = migrations._tables(db) - {"sqlite_sequence", "relay_schema"}
    return {t: sorted(repr(sorted((k, v) for k, v in dict(r).items() if k != "rowid"))
                      for r in db.execute(f"SELECT * FROM {t}")) for t in tables}


@pytest.mark.file_too
def test_everything_goes_over_and_the_file_stays(server, tmp_path):
    path = str(tmp_path / "relay.sqlite3")
    store = filled(path)
    before = everything(store._db)
    said: list[str] = []
    # (With the relay's file open still: a copy of it is what goes over.)
    counts = transfer.transfer(path, server.url("moved"), said.append)
    assert everything(store._db) == before and counts["users"] == 2 and counts["messages"] == 2
    store.close()
    moved = Store(server.url("moved"))
    assert everything(moved._db) == before
    assert moved.indexes_made == []
    # It goes on where the file ended.
    assert moved.session("token") == (GOLD, "")
    assert moved.find_verified("gold@example.ORG") == GOLD and moved.find_verified("+49151 2345678") == GOLD
    assert moved.get_escrow(GOLD) == (b"\x00\x01nonce", b"\xff\x00sealed")
    assert [d["device"] for d in moved.own_devices(GOLD)] == ["zinc", "iron", "tin"]
    assert moved.enqueue(GOLD, "", LEAD, "next", LEAD, "{}") > 2
    moved._db.execute("INSERT INTO devices(user_id, device, public_key, added_at) VALUES (?,'lead','k',1)", (GOLD,))
    assert [d["device"] for d in moved.own_devices(GOLD)][-1] == "lead"
    moved.close()
    assert not [p for p in tmp_path.iterdir() if p.is_dir()]        # (the copy is gone)
    # Not twice, and not over what is there.
    with pytest.raises(transfer.Refused, match="in use already"):
        transfer.transfer(path, server.url("moved"), said.append)


@pytest.mark.file_too
def test_what_has_no_place_on_a_server_is_left_out_and_said(server, tmp_path):
    path = str(tmp_path / "relay.sqlite3")
    filled(path).close()
    db = sqlite3.connect(path)                              # (foreign keys are not checked here)
    db.execute("INSERT INTO sessions(token_hash, user_id, device, expires_at) VALUES ('t', 'nobody', '', 99999999999)")
    db.execute("UPDATE users SET display_name=? WHERE user_id=?", ("Le\0ad", LEAD))
    db.commit()
    db.close()
    said: list[str] = []
    counts = transfer.transfer(path, server.url("odd"), said.append)
    assert counts["sessions"] == 1 and any("sessions" in s and "1 left out" in s for s in said)
    assert any("users" in s and "NUL taken out of 1" in s for s in said)
    moved = Store(server.url("odd"))
    assert moved.get_user(LEAD).display_name == "Lead"
    moved.close()


@pytest.mark.file_too
def test_a_move_that_breaks_off_leaves_nothing(server, tmp_path, monkeypatch):
    path, url = str(tmp_path / "relay.sqlite3"), server.url("broken")
    filled(path).close()
    rows = transfer._Table.rows

    def breaks(self, source):
        if self.name == "messages":
            raise RuntimeError("the disk is full")
        return rows(self, source)
    monkeypatch.setattr(transfer._Table, "rows", breaks)
    with pytest.raises(RuntimeError, match="the disk is full"):
        transfer.transfer(path, url, lambda _: None)
    monkeypatch.undo()
    assert transfer.transfer(path, url, lambda _: None)["users"] == 2


@pytest.mark.on_file
def test_what_is_no_relays_file_is_refused(tmp_path):
    with pytest.raises(transfer.Refused, match="there is no database"):
        transfer.transfer(str(tmp_path / "none.sqlite3"), "postgresql:///x")
    (tmp_path / "text").write_text("not a database, and longer than a header is" * 50)
    with pytest.raises(transfer.Refused, match="cannot be read"):
        transfer.transfer(str(tmp_path / "text"), "postgresql:///x")
    with pytest.raises(transfer.Refused, match="not a postgresql"):
        transfer.transfer(str(tmp_path / "text"), "relay.sqlite3")
