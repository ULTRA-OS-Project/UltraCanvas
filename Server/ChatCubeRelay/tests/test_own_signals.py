"""Signalling between the devices of one ID (1.15): two of an owner's devices
set up a direct link through the relay, to hand each other the history. A
signal a device sends to its own ID goes to that ID's other devices - not
back to the one it is from, and to nobody else."""

from __future__ import annotations

import pytest
from fastapi.testclient import TestClient

from chatcube_relay.app import create_app
from chatcube_relay.config import Settings

from test_devices import Device, Holder, signed_in
from test_relay import Person


@pytest.fixture
def client(tmp_path):
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3")))) as c:
        yield c


def owner_with(client, *names: str):
    """An owner on a main device, and one linked device for each name."""
    alice = Holder(client, "Alice").join(requests=True)
    linked = []
    for _ in names:
        device = Device()
        assert alice.put("add", device).status_code == 200
        linked.append((device, signed_in(client, alice.user_id, device)))
    return alice, linked


def next_frame(ws, kinds=("signal", "signal.undeliverable", "error")):
    """The next frame that is about signalling (the list of devices changes meanwhile, people come online)."""
    for _ in range(20):
        frame = ws.receive_json()
        if frame["type"] in kinds:
            return frame
    raise AssertionError("no signalling frame came")


def test_the_relay_says_that_it_passes_signals_between_own_devices(client):
    alice = Person(client, "Alice").join()
    r = alice.try_login()
    assert r.status_code == 200 and r.json()["own_signals"] is True


def test_the_relay_says_how_long_it_keeps_a_message(tmp_path):
    """A device that was away for longer than that asks the ID's other devices for what it missed."""
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3")))) as c:
        r = Person(c, "Alice").join().try_login()
        assert r.status_code == 200 and r.json()["keeps_seconds"] == 30 * 24 * 3600
    with TestClient(create_app(Settings(database=str(tmp_path / "short.sqlite3"), queue_ttl_seconds=3600))) as c:
        r = Person(c, "Bob").join().try_login()
        assert r.status_code == 200 and r.json()["keeps_seconds"] == 3600


def test_a_signal_to_ones_own_id_reaches_the_other_devices(client):
    alice, [(phone, as_phone), (tablet, as_tablet)] = owner_with(client, "Phone", "Tablet")
    bob = Person(client, "Bob").join(requests=True)
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    with client.websocket_connect("/v1/ws", headers=alice.auth) as desk, \
            client.websocket_connect("/v1/ws", headers=as_phone) as on_phone, \
            client.websocket_connect("/v1/ws", headers=as_tablet) as on_tablet, \
            client.websocket_connect("/v1/ws", headers=bob.auth) as theirs:
        for ws in (desk, on_phone, on_tablet, theirs):
            assert ws.receive_json()["type"] == "hello"
        payload = {"sdp": "v=0...", "fd": phone.id, "td": alice.device_id, "sig": "..."}
        on_phone.send_json({"type": "signal", "to": alice.user_id, "kind": "offer", "session": "s1", "payload": payload})
        passed = {"type": "signal", "from": alice.user_id, "kind": "offer", "session": "s1", "payload": payload}
        # Her other devices get it (which of them it is for is in what the device signed) ...
        assert next_frame(desk) == passed and next_frame(on_tablet) == passed
        # ... the phone does not get its own signal back, and is not told it went nowhere:
        on_phone.send_json({"type": "signal", "to": "0" * 32, "kind": "offer", "session": "s2", "payload": ""})
        assert next_frame(on_phone) == {"type": "signal.undeliverable", "to": "0" * 32, "session": "s2"}
        # and nobody else hears of it. (What Bob gets next is what he is sent himself.)
        desk.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s3", "payload": "for Bob"})
        assert next_frame(theirs) == {"type": "signal", "from": alice.user_id, "kind": "offer", "session": "s3",
                                      "payload": "for Bob"}
        # The answer goes the same way back.
        desk.send_json({"type": "signal", "to": alice.user_id, "kind": "answer", "session": "s1", "payload": "A"})
        assert next_frame(on_phone) == {"type": "signal", "from": alice.user_id, "kind": "answer", "session": "s1",
                                        "payload": "A"}
        assert next_frame(on_tablet)["kind"] == "answer"


def test_with_no_other_device_connected_the_sender_is_told(client):
    alice, [(phone, as_phone)] = owner_with(client, "Phone")
    with client.websocket_connect("/v1/ws", headers=as_phone) as on_phone:
        assert on_phone.receive_json()["type"] == "hello"
        # The main device is not connected: nothing to link with now.
        on_phone.send_json({"type": "signal", "to": alice.user_id, "kind": "offer", "session": "s1", "payload": "P"})
        assert next_frame(on_phone) == {"type": "signal.undeliverable", "to": alice.user_id, "session": "s1"}
    # An ID with one device has no other to reach.
    carol = Person(client, "Carol").join(requests=True)
    with client.websocket_connect("/v1/ws", headers=carol.auth) as c:
        assert c.receive_json()["type"] == "hello"
        c.send_json({"type": "signal", "to": carol.user_id, "kind": "offer", "session": "s1", "payload": "P"})
        assert next_frame(c) == {"type": "signal.undeliverable", "to": carol.user_id, "session": "s1"}


def test_only_ones_own_id_is_reached_that_way(client):
    alice, [(phone, as_phone)] = owner_with(client, "Phone")
    mallory = Person(client, "Mallory").join(requests=True)
    with client.websocket_connect("/v1/ws", headers=alice.auth) as desk, \
            client.websocket_connect("/v1/ws", headers=as_phone) as on_phone, \
            client.websocket_connect("/v1/ws", headers=mallory.auth) as m:
        for ws in (desk, on_phone, m):
            assert ws.receive_json()["type"] == "hello"
        # Somebody she has not let in reaches none of her devices, as before.
        m.send_json({"type": "signal", "to": alice.user_id, "kind": "offer", "session": "s1", "payload": "P"})
        assert next_frame(m) == {"type": "signal.undeliverable", "to": alice.user_id, "session": "s1"}
        # (Her devices heard nothing: what they get next is their own.)
        on_phone.send_json({"type": "signal", "to": alice.user_id, "kind": "ice", "session": "s2", "payload": "own"})
        assert next_frame(desk) == {"type": "signal", "from": alice.user_id, "kind": "ice", "session": "s2",
                                    "payload": "own"}
        # A kind that is none is none between own devices either.
        on_phone.send_json({"type": "signal", "to": alice.user_id, "kind": "rm -rf", "payload": ""})
        assert next_frame(on_phone)["error"] == "unknown_frame"
