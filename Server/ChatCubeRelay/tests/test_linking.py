"""Linking a device: the pairing a new device and an ID's main device talk
through before the new one can sign in, and what the owner sees of their
devices."""

from __future__ import annotations

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import app as relay_app
from chatcube_relay.app import LINK_ALPHABET, LINK_FRAMES, create_app
from chatcube_relay.config import Settings

from test_devices import Device, Holder, signed_in
from test_relay import Person


@pytest.fixture
def client(tmp_path):
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3")))) as c:
        yield c


def start(client: TestClient) -> dict:
    r = client.post("/v1/link")
    assert r.status_code == 200, r.text
    return r.json()


def talk(client: TestClient, link_id: str, headers=None, token=None, frame=None, after=0):
    body = {"after": after}
    if token is not None:
        body["token"] = token
    if frame is not None:
        body["frame"] = frame
    return client.post(f"/v1/link/{link_id}", headers=headers or {}, json=body)


def test_a_new_device_and_the_main_device_talk_through_a_pairing(client):
    alice = Holder(client, "Alice").join(requests=True)
    pairing = start(client)                                 # nobody is signed in on a new device
    assert len(pairing["code"]) == 8 and set(pairing["code"]) <= set(LINK_ALPHABET)
    assert pairing["expires_in"] == 600 and pairing["token"] and pairing["link_id"]
    link, token = pairing["link_id"], pairing["token"]

    # The new device leaves its first frame before anybody joined.
    r = talk(client, link, token=token, frame="hello").json()
    assert r["frames"] == [] and r["joined"] is False

    # The code as a person types it: lower case, with the dash it is shown with.
    typed = (pairing["code"][:4] + "-" + pairing["code"][4:]).lower()
    r = client.post("/v1/link/join", headers=alice.auth, json={"code": typed})
    assert r.status_code == 200 and r.json()["link_id"] == link and 0 < r.json()["expires_in"] <= 600

    r = talk(client, link, headers=alice.auth, frame="key").json()
    assert r["frames"] == ["hello"] and r["next"] == 1 and r["joined"] is True
    r = talk(client, link, token=token, frame="reveal").json()
    assert r["frames"] == ["key"] and r["next"] == 1 and r["joined"] is True
    # Each side is answered what the other left after the number it names.
    assert talk(client, link, headers=alice.auth, after=1).json()["frames"] == ["reveal"]
    assert talk(client, link, headers=alice.auth, after=2).json()["frames"] == []
    assert talk(client, link, token=token, after=0).json()["frames"] == ["key"]


def test_a_pairing_is_found_by_its_link_too(client):
    """What a QR code carries: the pairing's id, not its code."""
    alice = Holder(client, "Alice").join(requests=True)
    pairing = start(client)
    r = client.post("/v1/link/join", headers=alice.auth, json={"link_id": pairing["link_id"]})
    assert r.status_code == 200 and r.json()["link_id"] == pairing["link_id"]
    link = pairing["link_id"]
    other = link[:-1] + ("B" if link.endswith("A") else "A")    # an id ends in any of 64 characters
    for wrong in ({"link_id": other}, {"code": "ZZZZZZZZ"}, {"code": ""}, {}):
        r = client.post("/v1/link/join", headers=alice.auth, json=wrong)
        assert r.status_code == 404 and r.json()["error"] == "unknown_link"


def test_only_a_main_device_joins_a_pairing(client):
    alice, phone = Holder(client, "Alice").join(requests=True), Device()
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)
    pairing = start(client)
    # Nobody signed in; a linked device of the ID.
    assert client.post("/v1/link/join", json={"code": pairing["code"]}).status_code == 401
    r = client.post("/v1/link/join", headers=as_phone, json={"code": pairing["code"]})
    assert r.status_code == 403 and r.json()["error"] == "not_main"
    assert talk(client, pairing["link_id"], token=pairing["token"]).json()["joined"] is False
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 200


def test_a_pairing_is_joined_once(client):
    alice, mallory = Holder(client, "Alice").join(requests=True), Holder(client, "Mallory").join(requests=True)
    pairing = start(client)
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 200
    # Whoever else has the code - seen on the screen, or guessed - is too late.
    r = client.post("/v1/link/join", headers=mallory.auth, json={"code": pairing["code"]})
    assert r.status_code == 409 and r.json()["error"] == "conflict"
    r = client.post("/v1/link/join", headers=mallory.auth, json={"link_id": pairing["link_id"]})
    assert r.status_code == 409
    # The one who joined may ask again (a request that was lost on the way).
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 200


def test_only_its_two_sides_use_a_pairing(client):
    alice, mallory = Holder(client, "Alice").join(requests=True), Holder(client, "Mallory").join(requests=True)
    pairing = start(client)
    link, token = pairing["link_id"], pairing["token"]
    # Before anybody joined, no signed-in device is a side of it.
    assert talk(client, link, headers=alice.auth, frame="early").status_code == 401
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 200
    assert talk(client, link, token=token, frame="from the new device").status_code == 200
    # Another ID's device; nobody; a token that is not the pairing's.
    for headers, other in ((mallory.auth, None), ({}, None), ({}, "not-the-token"), (alice.auth, "not-the-token")):
        r = talk(client, link, headers=headers, token=other, frame="intruder")
        assert r.status_code == 401, (headers, other)
        assert client.post(f"/v1/link/{link}/close", headers=headers,
                           json={"token": other} if other else {}).status_code == 401
    # Nothing of theirs was left, and nothing was read by them.
    assert talk(client, link, headers=alice.auth).json()["frames"] == ["from the new device"]
    assert talk(client, link, token=token).json()["frames"] == []
    # A linked device of the same ID is not the device that joined.
    phone = Device()
    assert alice.put("add", phone).status_code == 200
    assert talk(client, link, headers=signed_in(client, alice.user_id, phone)).status_code == 401
    assert talk(client, "no-such-pairing", token=token).status_code == 404


def test_a_pairing_ends(client, monkeypatch):
    alice = Holder(client, "Alice").join(requests=True)
    # Closed by one of its sides.
    pairing = start(client)
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 200
    assert client.post(f"/v1/link/{pairing['link_id']}/close", json={"token": pairing["token"]}).status_code == 200
    assert talk(client, pairing["link_id"], token=pairing["token"]).status_code == 404
    assert talk(client, pairing["link_id"], headers=alice.auth).status_code == 404
    assert client.post("/v1/link/join", headers=alice.auth, json={"code": pairing["code"]}).status_code == 404
    assert client.post(f"/v1/link/{pairing['link_id']}/close", json={"token": "any"}).status_code == 200  # gone is gone

    other = start(client)
    assert client.post("/v1/link/join", headers=alice.auth, json={"link_id": other["link_id"]}).status_code == 200
    assert client.post(f"/v1/link/{other['link_id']}/close", headers=alice.auth, json={}).status_code == 200
    assert talk(client, other["link_id"], token=other["token"]).status_code == 404

    # After ten minutes.
    late = start(client)
    assert talk(client, late["link_id"], token=late["token"], frame="hello").status_code == 200
    real = relay_app.time.time
    monkeypatch.setattr(relay_app.time, "time", lambda: real() + 601)
    assert talk(client, late["link_id"], token=late["token"]).status_code == 404
    r = client.post("/v1/link/join", headers=alice.auth, json={"code": late["code"]})
    assert r.status_code == 404 and r.json()["error"] == "unknown_link"


def test_a_pairing_carries_only_so_much(client):
    alice = Holder(client, "Alice").join(requests=True)
    pairing = start(client)
    link, token = pairing["link_id"], pairing["token"]
    assert client.post("/v1/link/join", headers=alice.auth, json={"link_id": link}).status_code == 200
    for n in range(LINK_FRAMES):
        assert talk(client, link, token=token, frame=f"f{n}").status_code == 200
    r = talk(client, link, token=token, frame="one more")
    assert r.status_code == 400 and r.json()["error"] == "too_many_frames"
    # The other side has its own count, and still reads.
    r = talk(client, link, headers=alice.auth, frame="answer")
    assert r.status_code == 200 and len(r.json()["frames"]) == LINK_FRAMES
    assert talk(client, link, token=token, frame="x" * (64 * 1024 + 1)).status_code == 422


def test_starting_and_joining_are_limited(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), link_starts_per_client=3, link_joins_per_hour=4)
    with TestClient(create_app(settings)) as client:
        alice, bob = Holder(client, "Alice").join(requests=True), Holder(client, "Bob").join(requests=True)
        pairings = [start(client) for _ in range(3)]
        r = client.post("/v1/link")
        assert r.status_code == 429 and r.json()["error"] == "too_many_links"
        # Codes are short: guessing at them stops early, for the ID that guesses.
        for _ in range(4):
            assert client.post("/v1/link/join", headers=alice.auth, json={"code": "AAAAAAAA"}).status_code == 404
        r = client.post("/v1/link/join", headers=alice.auth, json={"code": pairings[0]["code"]})
        assert r.status_code == 429 and r.json()["error"] == "too_many_links"
        assert client.post("/v1/link/join", headers=bob.auth, json={"code": pairings[0]["code"]}).status_code == 200


def test_the_owner_sees_what_each_device_is_called_and_when_it_was_there(client):
    alice, bob, phone = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True), Device()
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)

    shown = client.get("/v1/devices", headers=alice.auth).json()["devices"]
    assert [(d["device"], d["main"], d["name"], d["online"]) for d in shown] == [
        (alice.device_id, True, "", False), (phone.id, False, "", False)]
    assert all(d["added_at"] > 0 and d["last_seen"] == 0 for d in shown)

    # A device names itself; the main device names any.
    r = client.put(f"/v1/devices/{phone.id}", headers=as_phone, json={"name": "  My   phone "})
    assert r.status_code == 200 and r.json()["devices"][1]["name"] == "My phone"
    assert client.put(f"/v1/devices/{phone.id}", headers=alice.auth, json={"name": "Phone"}).status_code == 200
    assert client.put(f"/v1/devices/{alice.device_id}", headers=alice.auth, json={"name": "Desk"}).status_code == 200
    r = client.put(f"/v1/devices/{alice.device_id}", headers=as_phone, json={"name": "Not yours"})
    assert r.status_code == 403 and r.json()["error"] == "forbidden"
    r = client.put("/v1/devices/0000000000000000", headers=alice.auth, json={"name": "Nobody"})
    assert r.status_code == 404 and r.json()["error"] == "unknown_device"
    assert client.put(f"/v1/devices/{phone.id}", headers=bob.auth, json={"name": "Bob's now"}).status_code in (403, 404)
    assert client.put(f"/v1/devices/{phone.id}", headers=as_phone, json={"name": "x" * 41}).status_code == 422

    with client.websocket_connect("/v1/ws", headers=as_phone) as socket:
        assert socket.receive_json()["type"] == "hello"
        shown = client.get("/v1/devices", headers=as_phone).json()["devices"]      # any device of the owner asks
        assert [(d["name"], d["online"]) for d in shown] == [("Desk", False), ("Phone", True)]
        assert shown[1]["last_seen"] > 0 and shown[0]["last_seen"] == 0
    shown = client.get("/v1/devices", headers=alice.auth).json()["devices"]
    assert shown[1]["online"] is False and shown[1]["last_seen"] > 0

    # Names and times are the owner's alone: a contact reads the signed list, and no more.
    theirs = client.get(f"/v1/users/{alice.user_id}/devices", headers=bob.auth).json()
    assert "devices" not in theirs and "Phone" not in str(theirs) and theirs["seq"] == 2
    # A device that is out is not shown.
    assert alice.put("remove", phone).status_code == 200
    assert [d["device"] for d in client.get("/v1/devices", headers=alice.auth).json()["devices"]] == [alice.device_id]


def test_a_new_name_is_told_to_the_owners_devices_alone(client):
    alice, bob = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True)
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    with client.websocket_connect("/v1/ws", headers=bob.auth) as theirs, \
            client.websocket_connect("/v1/ws", headers=alice.auth) as own:
        assert theirs.receive_json()["type"] == "hello"
        assert theirs.receive_json()["type"] == "presence"
        assert own.receive_json()["type"] == "hello"
        assert client.put(f"/v1/devices/{alice.device_id}", headers=alice.auth, json={"name": "Desk"}).status_code == 200
        assert own.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 1}
        theirs.send_json({"type": "ping"})
        assert theirs.receive_json() == {"type": "pong"}


def test_a_copy_for_the_writers_own_device_is_nobodys_request(tmp_path):
    """What somebody writes goes to their own other devices too, and that is
    not writing to a stranger - however much it is."""
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), messages_before_accepted=2)
    with TestClient(create_app(settings)) as client:
        alice, phone = Holder(client, "Alice").join(requests=True), Device()
        assert alice.put("add", phone).status_code == 200
        copies = [{"to": alice.user_id, "device": phone.id, "message_id": f"m-{n}", "conversation": "dm",
                   "envelope": "E"} for n in range(5)]
        r = client.post("/v1/messages", headers=alice.auth, json={"messages": copies})
        assert r.status_code == 200 and all(a["id"] for a in r.json()["accepted"])
        as_phone = signed_in(client, alice.user_id, phone)
        assert len(client.get("/v1/messages", headers=as_phone).json()["messages"]) == 5
        # The main device's own queue has none of them.
        assert client.get("/v1/messages", headers=alice.auth).json()["messages"] == []
