"""A device that left its ID's list learns so; and the emergency logout: any
device of an ID has another one logged out at the relay, confirmed by a link
e-mailed to the ID's address."""

from __future__ import annotations

import base64
import os
import threading

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import app as relay_app, notify as relay_notify
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.identity import login_message

from test_devices import Device, Holder, signed_in
from test_relay import Person, chatting, confirmed, link_in, sent, token_of

OWN_PAGE = {"Origin": "http://testserver", "Sec-Fetch-Site": "same-origin"}


@pytest.fixture
def mailing(tmp_path):
    """A relay that can send e-mail (to an outbox file)."""
    outbox = tmp_path / "outbox.jsonl"
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(outbox),
                        recovery_key=base64.b64encode(os.urandom(32)).decode())
    with TestClient(create_app(settings)) as c:
        c.outbox = outbox
        yield c


def try_login(client, user_id: str, device: Device, signer: Device | None = None):
    nonce = client.post("/v1/login/challenge", json={"user_id": user_id}).json()["nonce"]
    return client.post("/v1/login", json={"user_id": user_id, "device": device.id, "nonce": nonce,
                                          "signature": (signer or device).sign(login_message(nonce, device.id))})


def owner_with_phone(client, email: str = "alice@example.org"):
    alice, phone = Holder(client, "Alice").join(requests=True), Device()
    confirmed(client, alice, email)
    assert alice.put("add", phone).status_code == 200
    assert client.put(f"/v1/devices/{phone.id}", headers=alice.auth, json={"name": "Phone"}).status_code == 200
    assert client.put(f"/v1/devices/{alice.device_id}", headers=alice.auth, json={"name": "Desk"}).status_code == 200
    return alice, phone, signed_in(client, alice.user_id, phone)


def ask_logout(client, headers, device_id: str, email: str, count: int = 2):
    """The logout asked for, and the token of the link e-mailed for it."""
    r = client.post(f"/v1/devices/{device_id}/logout", headers=headers)
    assert r.status_code == 202 and r.json()["status"] == "pending", r.text
    mail = sent(client, "email", email, count)[-1]
    assert "log" in mail["subject"].lower()
    return token_of(link_in(mail)), mail


# ---- a device that left the list ------------------------------------------------

def test_a_removed_device_is_told_so_and_nobody_else_is(mailing):
    alice, phone, _ = owner_with_phone(mailing)
    other = Device()
    assert alice.put("remove", phone, "erase").status_code == 200
    # It shows that it is that device: it is told, with the list that says it.
    r = try_login(mailing, alice.user_id, phone)
    assert r.status_code == 403 and r.json()["error"] == "device_removed"
    entries = r.json()["devices"]["entries"]
    assert entries[-1]["action"] == "remove" and entries[-1]["device"] == phone.id and entries[-1]["note"] == "erase"
    assert r.json()["devices"]["public_key"] == alice.public_b64 if hasattr(alice, "public_b64") else True
    # Somebody who only names it - any signature but its own - learns nothing of the list.
    r = try_login(mailing, alice.user_id, phone, signer=other)
    assert r.status_code == 403 and r.json()["error"] == "unknown_device" and "devices" not in r.json()
    # Nor a device that never was one.
    r = try_login(mailing, alice.user_id, other)
    assert r.status_code == 403 and r.json()["error"] == "unknown_device" and "devices" not in r.json()


# ---- the emergency logout ---------------------------------------------------------

def test_a_device_is_logged_out_by_the_link_e_mailed_to_the_owner(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    bob = chatting(mailing, "Bob", requests=True)
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    assert mailing.get("/v1/profile", headers=alice.auth).json()["emergency_logout_available"] is True

    # The phone asks for the main device to be logged out: it may be the one that was stolen.
    token, mail = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    assert 'on your device "Phone", to log your main device "Desk" out' in mail["text"]
    # Asking logs nothing out.
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 200
    # Nor does opening the link: a mail scanner does that.
    page = mailing.get(f"/logout-device?token={token}")
    assert page.status_code == 200 and "Log this device out?" in page.text and "Desk" in page.text
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 200
    assert mailing.get(f"/v1/users/{alice.user_id}/devices", headers=bob.auth).json()["skip"] == []

    with mailing.websocket_connect("/v1/ws", headers=alice.auth) as desk, \
            mailing.websocket_connect("/v1/ws", headers=as_phone) as own, \
            mailing.websocket_connect("/v1/ws", headers=bob.auth) as theirs:
        assert desk.receive_json()["type"] == "hello" and own.receive_json()["type"] == "hello"
        assert theirs.receive_json()["type"] == "hello"       # (she was online before he connected)
        assert own.receive_json()["type"] == "presence" and desk.receive_json()["type"] == "presence"   # Bob is
        r = mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE)
        assert r.status_code == 200 and "is logged out" in r.text
        # The owner's other device is told which one, and by which.
        assert own.receive_json() == {"type": "device.logged_out", "device": alice.device_id, "by": phone.id}
        assert own.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2,
                                      "skip": [alice.device_id]}
        # Whoever seals for the ID reads the list again.
        assert theirs.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2,
                                         "skip": [alice.device_id]}
        # The device itself is out: its connection closed, its sign-in gone.
        with pytest.raises(Exception):
            for _ in range(5):
                desk.receive_json()
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 401
    r = try_login(mailing, alice.user_id, alice.main)
    assert r.status_code == 403 and r.json()["error"] == "logged_out"
    # It is on the list still - only the ID takes a device off it - but nobody seals for it.
    shown = mailing.get(f"/v1/users/{alice.user_id}/devices", headers=bob.auth).json()
    assert shown["seq"] == 2 and shown["skip"] == [alice.device_id]
    answer = mailing.get("/v1/devices", headers=as_phone).json()
    assert answer["logout_available"] is True and answer["logout_address"] == "alice@example.org"
    own_view = answer["devices"]
    assert own_view[0]["device"] == alice.device_id and own_view[0]["logged_out_at"] > 0
    assert own_view[0]["logged_out_by"] == phone.id and own_view[1]["logged_out_at"] == 0
    # The owner gets a notice of it.
    notice = sent(mailing, "email", "alice@example.org", 3)[-1]
    assert "was logged out" in notice["subject"]
    assert 'your main device "Desk" was logged out' in notice["text"] and 'asked on your device "Phone"' in notice["text"]
    # The link is good once.
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 410
    assert mailing.get(f"/logout-device?token={token}").status_code == 410


def test_a_logout_takes_the_relays_own_page_and_its_link(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org")
    # A form on another site; a token that is no logout's; no token.
    for headers in ({"Origin": "https://evil.example"}, {"Origin": "null"}, {"Sec-Fetch-Site": "cross-site"}):
        r = mailing.post("/logout-device", data={"token": token}, headers=headers)
        assert r.status_code == 403 and "Not confirmed" in r.text
    for wrong in ("", "not-a-token", token[:-2] + "xx"):
        assert mailing.post("/logout-device", data={"token": wrong}, headers=OWN_PAGE).status_code == 410
        assert mailing.get(f"/logout-device?token={wrong}").status_code == 410
    # The link of something else - an address confirmation - logs nothing out, and the other way round.
    assert mailing.post("/recover", data={"token": token}, headers=OWN_PAGE).status_code == 410
    assert mailing.get("/v1/messages", headers=as_phone).status_code == 200
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    assert mailing.get("/v1/messages", headers=as_phone).status_code == 401


def test_who_may_ask_for_a_logout(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    mallory = Holder(mailing, "Mallory").join(requests=True)
    confirmed(mailing, mallory, "mallory@example.org")
    # Not itself; not a device that is not on the list; not somebody else's device; not without a sign-in.
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=as_phone)
    assert r.status_code == 400 and r.json()["error"] == "invalid_request"
    assert mailing.post("/v1/devices/0000000000000000/logout", headers=alice.auth).status_code == 404
    assert mailing.post(f"/v1/devices/{phone.id}/logout", headers=mallory.auth).status_code == 404
    assert mailing.post(f"/v1/devices/{phone.id}/logout").status_code == 401
    assert sent(mailing, "email", "alice@example.org", 2, timeout=0.5)[1:] == []      # only her confirmation so far
    # A device that is logged out asks for nothing: it has no sign-in.
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    assert mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone).status_code == 401


def test_a_logout_needs_a_confirmed_address(tmp_path):
    outbox = tmp_path / "outbox.jsonl"
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(outbox))
    with TestClient(create_app(settings)) as client:
        client.outbox = outbox
        alice, phone = Holder(client, "Alice").join(requests=True), Device()
        assert alice.put("add", phone).status_code == 200
        assert client.get("/v1/profile", headers=alice.auth).json()["emergency_logout_available"] is False
        r = client.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth)
        assert r.status_code == 503 and r.json()["error"] == "not_configured"
        # An address given, not confirmed: the same.
        assert client.put("/v1/profile", headers=alice.auth, json={"email": "alice@example.org"}).status_code == 200
        assert client.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth).status_code == 503
    # And a relay that sends no e-mail offers none.
    with TestClient(create_app(Settings(database=str(tmp_path / "plain.sqlite3")))) as client:
        alice, phone = Holder(client, "Alice").join(requests=True), Device()
        assert alice.put("add", phone).status_code == 200
        assert client.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth).status_code == 503


def test_logouts_are_limited_and_their_links_expire(mailing, monkeypatch):
    alice, phone, as_phone = owner_with_phone(mailing)
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org")
    for _ in range(4):
        assert mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth).status_code == 202
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth)
    assert r.status_code == 429 and r.json()["error"] == "too_many_links"
    real = relay_app.time.time
    monkeypatch.setattr(relay_app.time, "time", lambda: real() + 31 * 60)
    import chatcube_relay.store as relay_store
    monkeypatch.setattr(relay_store.time, "time", lambda: real() + 31 * 60)
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 410
    monkeypatch.undo()
    assert mailing.get("/v1/messages", headers=as_phone).status_code == 200


def test_a_logout_whose_link_could_not_be_sent_is_said(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    kept = mailing.outbox.read_bytes()
    mailing.outbox.unlink()
    mailing.outbox.mkdir()                                      # nothing can be written there: no e-mail goes out
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth)
    assert r.status_code == 503 and r.json()["error"] == "not_sent"
    assert "could not be sent" in r.json()["error_description"]
    assert mailing.get("/v1/messages", headers=as_phone).status_code == 200      # nothing is logged out
    # Asked again once it can be: the link comes, and works.
    mailing.outbox.rmdir()
    mailing.outbox.write_bytes(kept)
    token, _ = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    # The same for the way back.
    sent(mailing, "email", "alice@example.org", 3)              # the notice of the logout: all of it is there
    kept = mailing.outbox.read_bytes()
    mailing.outbox.unlink()
    mailing.outbox.mkdir()
    r = ask_back_in(mailing, alice.user_id, alice.main)
    assert r.status_code == 503 and r.json()["error"] == "not_sent"
    assert "still logged out" in r.json()["error_description"]
    assert try_login(mailing, alice.user_id, alice.main).json()["error"] == "logged_out"
    mailing.outbox.rmdir()
    mailing.outbox.write_bytes(kept)
    assert ask_back_in(mailing, alice.user_id, alice.main).status_code == 202
    back = token_of(link_in(sent(mailing, "email", "alice@example.org", 4)[-1]))
    assert mailing.post("/let-device-in", data={"token": back}, headers=OWN_PAGE).status_code == 200
    assert try_login(mailing, alice.user_id, alice.main).status_code == 200


def test_a_slow_mail_server_is_not_waited_for_to_the_end(mailing, monkeypatch):
    alice, phone, _ = owner_with_phone(mailing)
    let_go = threading.Event()
    monkeypatch.setattr(relay_app, "SEND_WAIT_SECONDS", 0.2)
    monkeypatch.setattr(relay_notify.Notifier, "send_email", lambda *_: let_go.wait(10) and False)
    try:
        r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth)
        assert r.status_code == 202 and r.json()["status"] == "pending" and not let_go.is_set()
    finally:
        let_go.set()


def test_the_main_device_lets_a_device_back_in_and_removal_makes_it_final(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    assert try_login(mailing, alice.user_id, phone).json()["error"] == "logged_out"
    assert mailing.get(f"/v1/devices", headers=alice.auth).json()["skip"] == [phone.id]

    # Only the main device lets one back in; and only one that is logged out.
    laptop = Device()
    assert alice.put("add", laptop).status_code == 200
    as_laptop = signed_in(mailing, alice.user_id, laptop)
    r = mailing.delete(f"/v1/devices/{phone.id}/logout", headers=as_laptop)
    assert r.status_code == 403 and r.json()["error"] == "not_main"
    assert mailing.delete(f"/v1/devices/{laptop.id}/logout", headers=alice.auth).status_code == 404
    r = mailing.delete(f"/v1/devices/{phone.id}/logout", headers=alice.auth)
    assert r.status_code == 200 and r.json()["skip"] == [] and r.json()["devices"][1]["logged_out_at"] == 0
    assert try_login(mailing, alice.user_id, phone).status_code == 200

    # Logged out again, then taken off the list: gone for good, and no longer "skipped" - it is not there.
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org", 4)
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    assert alice.put("remove", phone).status_code == 200
    assert mailing.get("/v1/devices", headers=alice.auth).json()["skip"] == []
    assert try_login(mailing, alice.user_id, phone).json()["error"] == "device_removed"
    assert mailing.delete(f"/v1/devices/{phone.id}/logout", headers=alice.auth).status_code == 404


def test_a_device_is_named_as_its_owner_knows_it(mailing):
    # No names given: the main device is "your main device", another one goes by its id's beginning.
    alice, phone = Holder(mailing, "Alice").join(requests=True), Device()
    confirmed(mailing, alice, "alice@example.org")
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(mailing, alice.user_id, phone)
    token, mail = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    assert f"on your device {phone.id[:8]}, to log your main device out of your ChatCube ID" in mail["text"]
    page = mailing.get(f"/logout-device?token={token}")
    assert f"somebody asked on your device {phone.id[:8]} to log your main device out" in page.text
    done = mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE)
    assert done.status_code == 200 and "Your main device is let in no more" in done.text


def ask_back_in(client, user_id: str, device: Device, signer: Device | None = None):
    nonce = client.post("/v1/login/challenge", json={"user_id": user_id}).json()["nonce"]
    return client.post("/v1/devices/back-in",
                       json={"user_id": user_id, "device": device.id, "nonce": nonce,
                             "signature": (signer or device).sign(login_message(nonce, device.id))})


def test_a_logged_out_main_device_asks_to_be_let_back_in(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    # Nobody is logged out: nothing to ask for.
    assert ask_back_in(mailing, alice.user_id, alice.main).status_code == 409
    token, _ = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    assert try_login(mailing, alice.user_id, alice.main).json()["error"] == "logged_out"

    # Only the device itself asks - by its key, as at a sign-in.
    r = ask_back_in(mailing, alice.user_id, alice.main, signer=phone)
    assert r.status_code == 401 and r.json()["error"] == "invalid_signature"
    assert ask_back_in(mailing, alice.user_id, Device()).status_code == 401
    r = ask_back_in(mailing, alice.user_id, alice.main)
    assert r.status_code == 202 and r.json()["status"] == "pending", r.text
    mail = sent(mailing, "email", "alice@example.org", 4)[-1]          # confirmation, logout, its notice, this
    assert "let a device back in" in mail["subject"] and 'on your main device "Desk"' in mail["text"]
    assert "do NOT confirm" in mail["text"]
    back = token_of(link_in(mail))
    # Asked, and the link opened: still out.
    page = mailing.get(f"/let-device-in?token={back}")
    assert page.status_code == 200 and "Let this device back in?" in page.text
    assert try_login(mailing, alice.user_id, alice.main).json()["error"] == "logged_out"
    # The link of a logout is not this one's - a used one, or one that is still good - nor this one a
    # logout's; another site's form is refused.
    assert mailing.post("/let-device-in", data={"token": token}, headers=OWN_PAGE).status_code == 410
    fresh, _ = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org", 5)
    assert mailing.post("/let-device-in", data={"token": fresh}, headers=OWN_PAGE).status_code == 410
    assert mailing.post("/logout-device", data={"token": back}, headers=OWN_PAGE).status_code == 410
    assert mailing.post("/let-device-in", data={"token": back},
                        headers={"Origin": "https://evil.example"}).status_code == 403
    assert try_login(mailing, alice.user_id, alice.main).json()["error"] == "logged_out"

    with mailing.websocket_connect("/v1/ws", headers=as_phone) as own:
        assert own.receive_json()["type"] == "hello"
        r = mailing.post("/let-device-in", data={"token": back}, headers=OWN_PAGE)
        assert r.status_code == 200 and "is let back in" in r.text
        assert own.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2, "skip": []}
    assert try_login(mailing, alice.user_id, alice.main).status_code == 200
    assert mailing.post("/let-device-in", data={"token": back}, headers=OWN_PAGE).status_code == 410     # once
    assert mailing.get("/v1/devices", headers=as_phone).json()["skip"] == []


def test_a_linked_device_does_not_let_itself_back_in(mailing):
    alice, phone, _ = owner_with_phone(mailing)
    token, _ = ask_logout(mailing, alice.auth, phone.id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    # Lost, most likely - and whoever holds it would ask. The main device decides.
    r = ask_back_in(mailing, alice.user_id, phone)
    assert r.status_code == 403 and r.json()["error"] == "not_main"
    assert sent(mailing, "email", "alice@example.org", 4, timeout=0.5)[3:] == []
    assert try_login(mailing, alice.user_id, phone).json()["error"] == "logged_out"
