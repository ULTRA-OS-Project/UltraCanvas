"""UltraShield (relay 1.19): a new ID costs the computer that asks for it a
puzzle once its network has had a household's worth - harder each time the
network's count doubles, and never more than so many in an hour."""

from __future__ import annotations

import base64
import json
import time

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import shield
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings

from test_relay import Person

HOUR = 3600


def relay(tmp_path, **more):
    # Eight bits: a few hundred hashes, so the tests solve them as ChatCube
    # does and still run in no time.
    return TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3"),
                                          **{"register_puzzle": "auto", "puzzle_bits": 8, "puzzle_max_bits": 16,
                                             **more})))


def asked(person: Person, puzzle: dict | None = None, nonce: str | None = None):
    """The ID asked for - with the puzzle's solution, when there is one."""
    from chatcube_relay.identity import register_message
    body = {"public_key": person.public_b64, "display_name": person.name,
            "signature": person.sign(register_message(person.public_b64, person.name))}
    if puzzle is not None:
        body["puzzle"] = {"challenge": puzzle["challenge"],
                          "nonce": nonce if nonce is not None else shield.solve(puzzle["challenge"], puzzle["bits"])}
    return person.client.post("/v1/register", json=body)


def made(person: Person):
    """As ChatCube does it: asked, the puzzle solved if there is one, asked again."""
    r = asked(person)
    if r.status_code == 428:
        r = asked(person, r.json()["puzzle"])
    return r


# ---- the puzzle itself ---------------------------------------------------------------

def test_a_puzzle_is_solved_by_trying_and_checked_by_two_hashes():
    relays = shield.Shield()
    puzzle = relays.puzzle("a" * 32, 10)
    assert puzzle["bits"] == 10 and puzzle["algorithm"] == "sha256" and puzzle["expires_in"] == 600
    nonce = shield.solve(puzzle["challenge"], 10)
    assert nonce.isdigit() and shield.leading_zero_bits(shield.work(puzzle["challenge"], nonce)) >= 10
    assert relays.solved(puzzle["challenge"], nonce, "a" * 32) == ""
    # As often as it is shown: it is good for that ID and for nothing else.
    assert relays.solved(puzzle["challenge"], nonce, "a" * 32) == ""
    assert "another ID" in relays.solved(puzzle["challenge"], nonce, "b" * 32)
    # A number that does not solve it; and what is no number.
    wrong = next(str(n) for n in range(1000) if shield.leading_zero_bits(shield.work(puzzle["challenge"], str(n))) < 10)
    assert "does not solve" in relays.solved(puzzle["challenge"], wrong, "a" * 32)
    for no_number in ("", "12a", "-1", "1" * 21, " 5", "٣"):
        assert relays.solved(puzzle["challenge"], no_number, "a" * 32) != ""
    # It runs out.
    assert "run out" in relays.solved(puzzle["challenge"], nonce, "a" * 32, now=time.time() + 601)


def test_only_this_relay_s_puzzles_and_as_hard_as_it_made_them():
    relays, another = shield.Shield(), shield.Shield()
    puzzle = relays.puzzle("a" * 32, 12)
    nonce = shield.solve(puzzle["challenge"], 12)
    assert "not a puzzle" in another.solved(puzzle["challenge"], nonce, "a" * 32)       # another relay, or before a restart
    # An easier one written over the relay's signature is not the relay's.
    payload, mac = puzzle["challenge"].split(".")
    said = json.loads(base64.urlsafe_b64decode(payload + "=" * (-len(payload) % 4)))
    easy = base64.urlsafe_b64encode(json.dumps({**said, "bits": 1}).encode()).decode().rstrip("=") + "." + mac
    assert "not a puzzle" in relays.solved(easy, shield.solve(easy, 1), "a" * 32)
    for junk in ("", "no dot", ".", "a.b", payload + ".", "." + mac):
        assert relays.solved(junk, "1", "a" * 32) != ""


def test_how_hard_follows_how_many():
    wanted = lambda asked, everywhere=0: shield.bits_wanted(asked, everywhere, 3, 200, 20, 28)
    # A household's IDs are free; then each doubling of what came after costs a bit, which doubles the work.
    assert [wanted(n) for n in range(3)] == [0, 0, 0]
    assert [wanted(n) for n in (3, 4, 5, 6, 9, 10, 17, 18, 34, 66, 130)] == [21, 22, 22, 23, 23, 24, 24, 25, 26, 27, 28]
    assert wanted(10_000) == 28                                      # never past the most
    # A flood from many networks: also who asked for none yet.
    assert wanted(0, everywhere=199) == 0 and wanted(0, everywhere=200) == 20 and wanted(1, everywhere=5000) == 20
    # What a thousand IDs an hour from one network would cost, in hashes - and what three do.
    cost = sum(2 ** wanted(n) for n in range(1000))
    assert cost > 2 ** 37 and sum(2 ** wanted(n) for n in range(3) if wanted(n)) == 0


def test_a_network_is_a_household_not_an_address():
    assert shield.network_of("203.0.113.7") == shield.network_of("203.0.113.250") == "203.0.113.0/24"
    assert shield.network_of("203.0.114.7") != shield.network_of("203.0.113.7")
    assert shield.network_of("2001:db8:1:2ff::1") == shield.network_of("2001:db8:1:200:ffff::9") == "2001:db8:1:200::/56"
    assert shield.network_of("2001:db8:1:300::1") != shield.network_of("2001:db8:1:200::1")
    assert shield.network_of("::ffff:203.0.113.7") == "203.0.113.0/24"
    assert shield.network_of("testclient") == "testclient" and shield.network_of("?") == "?"
    assert shield.leading_zero_bits(bytes([0, 0, 0x1f])) == 19 and shield.leading_zero_bits(b"\x00" * 4) == 32
    assert shield.leading_zero_bits(b"\x80") == 0


# ---- asking the relay for an ID ------------------------------------------------------------

def test_a_household_s_ids_are_free_and_the_next_costs_a_puzzle(tmp_path):
    with relay(tmp_path) as c:
        for name in ("Ann", "Ben", "Cleo"):
            assert asked(Person(c, name)).status_code == 200
        dan = Person(c, "Dan")
        r = asked(dan)
        assert r.status_code == 428 and r.json()["error"] == "puzzle_required"
        puzzle = r.json()["puzzle"]
        assert puzzle["bits"] == 9 and puzzle["algorithm"] == "sha256"
        assert "update ChatCube" in r.json()["error_description"]          # what a ChatCube from before reads
        assert c.post("/v1/login/challenge", json={"user_id": dan.user_id}).status_code == 404   # no ID yet
        # Not solved: another puzzle, no ID.
        wrong = next(str(n) for n in range(1000)
                     if shield.leading_zero_bits(shield.work(puzzle["challenge"], str(n))) < puzzle["bits"])
        r = asked(dan, puzzle, wrong)
        assert r.status_code == 428 and "not solved" in r.json()["error_description"]
        # Somebody else's solved puzzle is not Dan's.
        eve = Person(c, "Eve")
        theirs = asked(eve).json()["puzzle"]
        r = asked(dan, theirs)                  # solved, and shown with Dan's key
        assert r.status_code == 428
        # Solved: the ID, and it signs in as any.
        assert asked(dan, puzzle).status_code == 200
        assert dan.begin().status_code == 200
        dan.login()
        # An ID that exists is not made again, and asks nothing.
        assert asked(dan).status_code == 200 and asked(Person(c, "Ann2")).status_code == 428


def test_the_price_rises_with_the_network_s_ids(tmp_path):
    with relay(tmp_path) as c:
        bits = []
        for n in range(12):
            person = Person(c, f"P{n}")
            r = asked(person)
            bits.append(r.json()["puzzle"]["bits"] if r.status_code == 428 else 0)
            if r.status_code == 428:
                assert asked(person, r.json()["puzzle"]).status_code == 200
        assert bits == [0, 0, 0, 9, 10, 10, 11, 11, 11, 11, 12, 12]


def test_asking_for_puzzles_does_not_keep_them_cheap(tmp_path):
    with relay(tmp_path) as c:
        # Twenty puzzles asked for, to solve them all at the first one's price?
        puzzles = [(p, asked(p).json().get("puzzle")) for p in (Person(c, f"P{n}") for n in range(23))][3:]
        assert [puzzle["bits"] for _, puzzle in puzzles] == sorted(puzzle["bits"] for _, puzzle in puzzles)
        assert puzzles[0][1]["bits"] == 9 and puzzles[-1][1]["bits"] == 13
        # Each is still good for its ID, as hard as it was made.
        for person, puzzle in (puzzles[0], puzzles[-1]):
            assert asked(person, puzzle).status_code == 200


def test_no_more_than_so_many_ids_for_a_network_in_an_hour(tmp_path, monkeypatch):
    with relay(tmp_path, register_most_per_hour=6) as c:
        answers = [made(Person(c, f"P{n}")).status_code for n in range(8)]
        assert answers == [200] * 6 + [429, 429]
        assert made(Person(c, "late")).json()["error"] == "too_many_ids"
        # An hour later the network starts again.
        later = time.time() + HOUR + 60
        monkeypatch.setattr(time, "time", lambda: later)
        assert asked(Person(c, "next")).status_code == 200


def test_a_flood_from_many_networks_makes_every_id_cost(tmp_path):
    with relay(tmp_path, register_free_per_hour=1000, register_free_per_hour_total=5) as c:
        assert [asked(Person(c, f"P{n}")).status_code for n in range(5)] == [200] * 5
        r = asked(Person(c, "sixth"))
        assert r.status_code == 428 and r.json()["puzzle"]["bits"] == 8


def test_a_relay_may_ask_always_or_never(tmp_path):
    (tmp_path / "a").mkdir(), (tmp_path / "b").mkdir()
    with relay(tmp_path / "a", register_puzzle="always") as c:
        r = asked(Person(c, "first"))
        assert r.status_code == 428 and r.json()["puzzle"]["bits"] == 8
        assert made(Person(c, "second")).status_code == 200
    with relay(tmp_path / "b", register_puzzle="off", register_most_per_hour=2) as c:
        assert [asked(Person(c, f"P{n}")).status_code for n in range(8)] == [200] * 8


def test_what_forty_new_ids_from_one_address_take_now(tmp_path):
    # The measurement of 1.19 (tests/test_phone_plans.py), at the relay's own numbers: three for
    # nothing, and each of the other thirty-seven a puzzle of 2^21 to 2^26 hashes.
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3"), register_puzzle="auto"))) as c:
        free = [asked(Person(c, f"bot{n}")).status_code for n in range(3)]
        assert free == [200, 200, 200]
        r = asked(Person(c, "bot3"))
        assert r.status_code == 428 and r.json()["puzzle"]["bits"] == 21
        assert asked(Person(c, "bot3"), r.json()["puzzle"], "12345").status_code == 428
    assert sum(2 ** shield.bits_wanted(n, n, 3, 200, 20, 28) for n in range(3, 40)) > 600_000_000


def test_the_settings_say_how(monkeypatch):
    for name, value in (("CHATCUBE_RELAY_REGISTER_PUZZLE", "Always"), ("CHATCUBE_RELAY_PUZZLE_BITS", "12"),
                        ("CHATCUBE_RELAY_PUZZLE_MAX_BITS", "9"), ("CHATCUBE_RELAY_REGISTER_FREE_PER_HOUR", "7"),
                        ("CHATCUBE_RELAY_REGISTER_MOST_PER_HOUR", "90")):
        monkeypatch.setenv(name, value)
    s = Settings.from_environment()
    assert (s.register_puzzle, s.puzzle_bits, s.puzzle_max_bits) == ("always", 12, 12)      # never easier than the start
    assert (s.register_free_per_hour, s.register_most_per_hour) == (7, 90)
    monkeypatch.setenv("CHATCUBE_RELAY_REGISTER_PUZZLE", "sometimes")
    with pytest.raises(ValueError):
        Settings.from_environment()
