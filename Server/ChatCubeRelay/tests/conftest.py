"""For every test: a relay that asks no puzzle for a new ID, unless the test
sets it up with one. The tests make IDs by the dozen from one address - which
is what the puzzle is there to make expensive (chatcube_relay/shield.py;
tests/test_shield.py is where it is asked for)."""

import pytest

from chatcube_relay.config import Settings


@pytest.fixture(autouse=True)
def ids_cost_nothing_unless_asked(monkeypatch):
    made = Settings.__init__

    def without_a_puzzle(self, *arguments, **named):
        named.setdefault("register_puzzle", "off")
        made(self, *arguments, **named)

    monkeypatch.setattr(Settings, "__init__", without_a_puzzle)
