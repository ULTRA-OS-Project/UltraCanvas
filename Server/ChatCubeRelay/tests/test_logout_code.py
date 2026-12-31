"""The emergency logout confirmed by the code of an authenticator instead of
the e-mailed link: an authenticator the ID's main device registers, whose
codes the relay checks - and, with one registered, nothing else confirms a
logout or lets the main device back in."""

from __future__ import annotations

import time

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import totp
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings

from test_devices import Device, Holder, signed_in
from test_logout import OWN_PAGE, ask_logout, mailing, owner_with_phone, try_login  # noqa: F401 (mailing: a fixture)
from test_relay import Person, chatting, link_in, sent, token_of
from chatcube_relay.identity import login_message

KEY = "JBSWY3DPEHPK3PXPJBSWY3DPEHPK3PXP"        # what an authenticator app is given (Base32, 160 bits)
SECRET = totp.decode_secret(KEY)


def code(ahead: int = 0) -> str:
    """What the authenticator shows now - or `ahead` half minutes from now."""
    return totp.code_at(SECRET, totp.step_of(time.time()) + ahead)


def codes() -> tuple[str, str, str]:
    """The code before the present one, the present one and the next, read
    off one clock - for a test that uses them one after the other."""
    step = totp.step_of(time.time())
    return totp.code_at(SECRET, step - 1), totp.code_at(SECRET, step), totp.code_at(SECRET, step + 1)


def wrong() -> str:
    """Six digits that are no code of the three half minutes around now."""
    near = {code(-1), code(), code(1)}
    return next(c for c in ("000000", "111111", "222222", "333333") if c not in near)


def registered(client, alice) -> None:
    r = client.put("/v1/profile/authenticator", headers=alice.auth, json={"secret": KEY, "code": code()})
    assert r.status_code == 200 and r.json()["logout_by"] == "code", r.text


def back_in(client, user_id: str, device: Device, typed: str | None = None):
    nonce = client.post("/v1/login/challenge", json={"user_id": user_id}).json()["nonce"]
    body = {"user_id": user_id, "device": device.id, "nonce": nonce,
            "signature": device.sign(login_message(nonce, device.id))}
    if typed is not None:
        body["code"] = typed
    return client.post("/v1/devices/back-in", json=body)


# ---- the codes ------------------------------------------------------------------------

def test_the_codes_are_the_ones_every_authenticator_makes():
    # RFC 6238, appendix B (SHA-1), the last six digits of each.
    secret = b"12345678901234567890"
    for at, expected in ((59, "287082"), (1111111109, "081804"), (1111111111, "050471"),
                         (1234567890, "005924"), (2000000000, "279037"), (20000000000, "353130")):
        assert totp.code_at(secret, totp.step_of(at)) == expected
    # The key as an app shows it: Base32, in any case, spaced or not.
    assert totp.decode_secret("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ") == secret
    assert totp.decode_secret("gezd gnbv gy3t qojq gezd gnbv gy3t qojq") == secret
    assert totp.decode_secret("GEZDGNBVGY3TQOJQ") == secret[:10]
    for no_key in ("", "GEZDGNBVGY3TQOJ", "GEZDGNBV", "not base32 at all!", "1" * 32, "A" * 200, None, 5):
        assert totp.decode_secret(no_key) is None

    now = 1111111109
    step = totp.step_of(now)
    # The present half minute, and one either side for a clock that is off - no further.
    assert totp.verify(secret, "081804", now) == step
    assert totp.verify(secret, " 081 804 ", now) == step
    assert totp.verify(secret, totp.code_at(secret, step - 1), now) == step - 1
    assert totp.verify(secret, totp.code_at(secret, step + 1), now) == step + 1
    assert totp.verify(secret, totp.code_at(secret, step - 2), now) is None
    assert totp.verify(secret, totp.code_at(secret, step + 2), now) is None
    # Six of the digits 0-9, and nothing else - other scripts' digits included.
    for no_code in ("", "81804", "0818040", "08180a", "abcdef", None, 81804,
                    "\uff10\uff18\uff11\uff18\uff10\uff14", "\u0660\u0668\u0661\u0668\u0660\u0664", "08180\u00e9"):
        assert totp.verify(secret, no_code, now) is None


# ---- registering one ------------------------------------------------------------------

def test_the_main_device_registers_the_authenticator(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    shown = mailing.get("/v1/devices", headers=as_phone).json()
    assert shown["logout_by"] == "email" and shown["logout_code_available"] is True
    assert shown["logout_address"] == "alice@example.org"
    profile = mailing.get("/v1/profile", headers=alice.auth).json()
    assert profile["emergency_logout"] == "email" and profile["authenticator_available"] is True

    # A linked device does not: one that could would need nothing else to log the others out.
    r = mailing.put("/v1/profile/authenticator", headers=as_phone, json={"secret": KEY, "code": code()})
    assert r.status_code == 403 and r.json()["error"] == "not_main"
    # No key; and a key whose code the one registering it does not have.
    for no_key in ("", "ABC", "JBSWY3DP", "not a key at all"):
        r = mailing.put("/v1/profile/authenticator", headers=alice.auth, json={"secret": no_key, "code": code()})
        assert r.status_code == 400 and r.json()["error"] == "invalid_request"
    r = mailing.put("/v1/profile/authenticator", headers=alice.auth, json={"secret": KEY, "code": wrong()})
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    assert mailing.get("/v1/devices", headers=as_phone).json()["logout_by"] == "email"

    with mailing.websocket_connect("/v1/ws", headers=as_phone) as own:
        assert own.receive_json()["type"] == "hello"
        r = mailing.put("/v1/profile/authenticator", headers=alice.auth, json={"secret": KEY, "code": code()})
        assert r.status_code == 200, r.text
        # The owner's other device asks again what confirms a logout.
        assert own.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2}
    # Said to every device of the owner - and no address is named: no link goes there.
    for auth in (alice.auth, as_phone):
        shown = mailing.get("/v1/devices", headers=auth).json()
        assert shown["logout_available"] is True and shown["logout_by"] == "code" and shown["logout_address"] == ""
    profile = mailing.get("/v1/profile", headers=as_phone).json()
    assert profile["emergency_logout"] == "code" and profile["emergency_logout_available"] is True
    # The owner is told by e-mail: somebody with their main device could have done it.
    notice = sent(mailing, "email", "alice@example.org", 2)[-1]
    assert "authenticator" in notice["subject"] and 'your main device "Desk" registered' in notice["text"]

    # Taking it off is the main device's too; the link confirms a logout again.
    assert mailing.delete("/v1/profile/authenticator", headers=as_phone).status_code == 403
    assert mailing.get("/v1/devices", headers=as_phone).json()["logout_by"] == "code"
    r = mailing.delete("/v1/profile/authenticator", headers=alice.auth)
    assert r.status_code == 200 and r.json()["logout_by"] == "email"
    assert r.json()["logout_address"] == "alice@example.org"
    assert "e-mailed link again" in sent(mailing, "email", "alice@example.org", 3)[-1]["subject"]
    assert mailing.delete("/v1/profile/authenticator", headers=alice.auth).status_code == 404
    ask_logout(mailing, as_phone, alice.device_id, "alice@example.org", 4)


@pytest.mark.on_file
def test_the_secret_is_kept_sealed(mailing, tmp_path):
    alice, _, _ = owner_with_phone(mailing)
    registered(mailing, alice)
    raw = (tmp_path / "relay.sqlite3").read_bytes()
    assert SECRET not in raw and KEY.encode() not in raw


def test_a_relay_without_a_recovery_key_keeps_no_authenticator(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(tmp_path / "outbox.jsonl"))
    with TestClient(create_app(settings)) as client:
        client.outbox = tmp_path / "outbox.jsonl"
        alice = Holder(client, "Alice").join(requests=True)
        assert client.get("/v1/devices", headers=alice.auth).json()["logout_code_available"] is False
        assert client.get("/v1/profile", headers=alice.auth).json()["authenticator_available"] is False
        r = client.put("/v1/profile/authenticator", headers=alice.auth, json={"secret": KEY, "code": code()})
        assert r.status_code == 503 and r.json()["error"] == "not_configured"


# ---- a logout confirmed by the code -------------------------------------------------------

def test_a_logout_is_confirmed_by_the_code_at_once(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    bob = chatting(mailing, "Bob", requests=True)
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    registered(mailing, alice)
    mails = len(sent(mailing, "email", "alice@example.org", 2))

    # Without the code nothing happens - and no link is sent in its place.
    for body in (None, {}, {"code": ""}, {"code": "   "}):
        r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json=body)
        assert r.status_code == 403 and r.json()["error"] == "code_required", r.text
    for no_code in (wrong(), "12345", "\uff11\uff12\uff13\uff14\uff15\uff16", "abcdef"):
        r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": no_code})
        assert r.status_code == 403 and r.json()["error"] == "wrong_code", r.text
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 200
    assert len(sent(mailing, "email", "alice@example.org", mails)) == mails

    # The phone has the main device logged out: it may be the one that was stolen.
    with mailing.websocket_connect("/v1/ws", headers=alice.auth) as desk, \
            mailing.websocket_connect("/v1/ws", headers=as_phone) as own, \
            mailing.websocket_connect("/v1/ws", headers=bob.auth) as theirs:
        assert desk.receive_json()["type"] == "hello" and own.receive_json()["type"] == "hello"
        assert theirs.receive_json()["type"] == "hello"
        assert own.receive_json()["type"] == "presence" and desk.receive_json()["type"] == "presence"
        r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": code()})
        assert r.status_code == 200 and r.json() == {"status": "done"}, r.text
        assert own.receive_json() == {"type": "device.logged_out", "device": alice.device_id, "by": phone.id}
        assert own.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2,
                                      "skip": [alice.device_id]}
        assert theirs.receive_json() == {"type": "devices.update", "user_id": alice.user_id, "seq": 2,
                                         "skip": [alice.device_id]}
        with pytest.raises(Exception):
            for _ in range(5):
                desk.receive_json()
    # At once: no link, no page. Its sign-in is gone and it gets no new one.
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 401
    r = try_login(mailing, alice.user_id, alice.main)
    assert r.status_code == 403 and r.json()["error"] == "logged_out"
    assert mailing.get(f"/v1/users/{alice.user_id}/devices", headers=bob.auth).json()["skip"] == [alice.device_id]
    notice = sent(mailing, "email", "alice@example.org", mails + 1)[-1]
    assert "was logged out" in notice["subject"]
    assert "confirmed with the code of your authenticator" in notice["text"]
    assert 'your main device "Desk" was logged out' in notice["text"] and "http" not in notice["text"]


def test_a_code_is_good_once(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    tablet = Device()
    assert alice.put("add", tablet).status_code == 200
    registered(mailing, alice)
    before, used, after = codes()
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth, json={"code": used})
    assert r.status_code == 200, r.text
    # Whoever saw it typed has nothing: the same code logs nothing else out.
    r = mailing.post(f"/v1/devices/{tablet.id}/logout", headers=alice.auth, json={"code": used})
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    # Nor one from before it.
    r = mailing.post(f"/v1/devices/{tablet.id}/logout", headers=alice.auth, json={"code": before})
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    assert [d["logged_out_at"] > 0 for d in mailing.get("/v1/devices", headers=alice.auth).json()["devices"]] == \
        [False, True, False]
    # The next one the authenticator shows does.
    r = mailing.post(f"/v1/devices/{tablet.id}/logout", headers=alice.auth, json={"code": after})
    assert r.status_code == 200, r.text


def test_the_link_is_no_way_around_the_code(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    # A link asked for before the owner chose the code - by whoever has the phone, and her mailbox.
    token, _ = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    registered(mailing, alice)
    r = mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE)
    assert r.status_code == 410 and "code of its authenticator" in r.text
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 200
    assert mailing.get("/v1/devices", headers=alice.auth).json()["devices"][0]["logged_out_at"] == 0


def test_a_stolen_device_does_not_use_up_the_owners_tries(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    registered(mailing, alice)
    # Whoever has the phone guesses - five times an hour, and no more.
    for _ in range(5):
        r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": wrong()})
        assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": code()})
    assert r.status_code == 429 and r.json()["error"] == "too_many_tries"
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 200
    # Her own device's tries are its own: she logs the phone out all the same.
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=alice.auth, json={"code": code()})
    assert r.status_code == 200, r.text
    assert mailing.get("/v1/messages", headers=as_phone).status_code == 401


def test_links_are_limited_for_each_device_by_itself(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    for n in range(5):
        ask_logout(mailing, as_phone, alice.device_id, "alice@example.org", 2 + n)
    r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone)
    assert r.status_code == 429 and r.json()["error"] == "too_many_links"
    # The phone asked too often; the main device still gets its link.
    ask_logout(mailing, alice.auth, phone.id, "alice@example.org", 7)


def test_the_main_device_comes_back_with_the_code(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    registered(mailing, alice)
    mails = len(sent(mailing, "email", "alice@example.org", 2))
    _, used, after = codes()
    r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": used})
    assert r.status_code == 200, r.text
    sent(mailing, "email", "alice@example.org", mails + 1)        # (the notice of it)

    # Whoever has the main device has not the authenticator: no code, a wrong one, the one used.
    r = back_in(mailing, alice.user_id, alice.main)
    assert r.status_code == 403 and r.json()["error"] == "code_required"
    r = back_in(mailing, alice.user_id, alice.main, wrong())
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    r = back_in(mailing, alice.user_id, alice.main, used)
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"
    assert try_login(mailing, alice.user_id, alice.main).status_code == 403
    # No link was sent for any of it.
    assert len(sent(mailing, "email", "alice@example.org", mails + 1)) == mails + 1
    # The owner has: the main device is let back in at once.
    r = back_in(mailing, alice.user_id, alice.main, after)
    assert r.status_code == 200 and r.json() == {"status": "done"}, r.text
    assert try_login(mailing, alice.user_id, alice.main).status_code == 200
    assert mailing.get("/v1/devices", headers=as_phone).json()["devices"][0]["logged_out_at"] == 0
    # The code that let it back in is used as any other: it logs nothing out afterwards.
    r = mailing.post(f"/v1/devices/{phone.id}/logout", headers=signed_in(mailing, alice.user_id, alice.main),
                     json={"code": after})
    assert r.status_code == 403 and r.json()["error"] == "wrong_code"


def test_a_link_to_come_back_is_no_way_around_the_code(mailing):
    alice, phone, as_phone = owner_with_phone(mailing)
    token, _ = ask_logout(mailing, as_phone, alice.device_id, "alice@example.org")
    assert mailing.post("/logout-device", data={"token": token}, headers=OWN_PAGE).status_code == 200
    # The main device asks for its way back, by link ...
    r = back_in(mailing, alice.user_id, alice.main)
    assert r.status_code == 202
    mail = sent(mailing, "email", "alice@example.org", 4)[-1]
    way_back = token_of(link_in(mail))
    # ... and the owner had chosen the code meanwhile (her spare device became the main one, say):
    # written straight into the store, since no main device is signed in to do it.
    mailing.app.state.store.put_authenticator(alice.user_id, b"0" * 12, b"sealed")
    r = mailing.post("/let-device-in", data={"token": way_back}, headers=OWN_PAGE)
    assert r.status_code == 410 and "code of its authenticator" in r.text
    assert try_login(mailing, alice.user_id, alice.main).status_code == 403


def test_an_owner_without_an_address_logs_out_by_code(mailing):
    alice, phone = Holder(mailing, "Alma").join(requests=True), Device()
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(mailing, alice.user_id, phone)
    shown = mailing.get("/v1/devices", headers=as_phone).json()
    assert shown["logout_available"] is False and shown["logout_code_available"] is True
    assert mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone).status_code == 503
    registered(mailing, alice)
    shown = mailing.get("/v1/devices", headers=as_phone).json()
    assert shown["logout_available"] is True and shown["logout_by"] == "code"
    r = mailing.post(f"/v1/devices/{alice.device_id}/logout", headers=as_phone, json={"code": code()})
    assert r.status_code == 200, r.text
    assert mailing.get("/v1/messages", headers=alice.auth).status_code == 401
