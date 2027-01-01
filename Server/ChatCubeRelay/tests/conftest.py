# Server/ChatCubeRelay/tests/conftest.py
# The same tests on a PostgreSQL server: with CHATCUBE_RELAY_TEST_POSTGRES set
# to the URL of a database the tests may use, every relay a test starts on a
# file (tmp_path / "relay.sqlite3") keeps its data there instead - each file a
# schema of its own, the same one when the test opens it again, dropped after
# the test. Nothing outside those schemas is touched.
#
#   CHATCUBE_RELAY_TEST_POSTGRES=postgresql:///relaytest python -m pytest -q
#
# A test marked `on_file` is about the file itself, and is left out then; one
# that asks for the fixture `server` needs the server, and is left out without;
# one marked `file_too` has a real file beside the server.
# And for every test: a relay that asks no puzzle for a new ID, unless the test
# sets it up with one. The tests make IDs by the dozen from one address - which
# is what the puzzle is there to make expensive (chatcube_relay/shield.py;
# tests/test_shield.py is where it is asked for).
# Version: 0.1.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
import hashlib
import os
import uuid

import pytest

from chatcube_relay import database, store
from chatcube_relay.config import Settings

SERVER = os.environ.get("CHATCUBE_RELAY_TEST_POSTGRES", "")


def pytest_configure(config):
    config.addinivalue_line("markers", "on_file: about the database file itself, not run on a server")
    config.addinivalue_line("markers", "file_too: uses a database file beside the server")


class Schemas:
    def __init__(self) -> None:
        import psycopg
        self.admin = psycopg.connect(SERVER, autocommit=True)
        self.made: dict[str, str] = {}
        self.run = uuid.uuid4().hex[:8]

    def url(self, path: str) -> str:
        """The server's URL for what would be the file `path`."""
        if path not in self.made:
            name = f"t{self.run}_{hashlib.sha256(path.encode()).hexdigest()[:12]}"
            self.admin.execute(f"CREATE SCHEMA {name}")
            self.made[path] = name
        return f"{SERVER}{'&' if '?' in SERVER else '?'}options=-csearch_path%3D{self.made[path]}"

    def close(self) -> None:
        for name in self.made.values():
            self.admin.execute(f"DROP SCHEMA {name} CASCADE")
        self.admin.close()


@pytest.fixture
def server():
    if not SERVER:
        pytest.skip("no CHATCUBE_RELAY_TEST_POSTGRES")
    schemas = Schemas()
    yield schemas
    schemas.close()


@pytest.fixture(autouse=True)
def every_relay_on_the_server(request, monkeypatch):
    if not SERVER or request.node.get_closest_marker("file_too"):
        yield
        return
    if request.node.get_closest_marker("on_file"):
        pytest.skip("about the database file")
    schemas = request.getfixturevalue("server")
    opened = database.open_database
    monkeypatch.setattr(store, "open_database", lambda path: opened(
        path if database.is_postgres(path) else schemas.url(path)))
    yield


@pytest.fixture(autouse=True)
def ids_cost_nothing_unless_asked(monkeypatch):
    made = Settings.__init__

    def without_a_puzzle(self, *arguments, **named):
        named.setdefault("register_puzzle", "off")
        made(self, *arguments, **named)

    monkeypatch.setattr(Settings, "__init__", without_a_puzzle)
