"""An ID back on a computer that has its key and is none of its devices: the
key shows whose computer it is, the link e-mailed to the owner that they want
it - with no recovery copy, and no key handed out."""

from __future__ import annotations

import time

from fastapi.testclient import TestClient

from chatcube_relay import devices
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.identity import login_message, recover_message

from test_devices import Device, Holder
from test_logout import OWN_PAGE, mailing  # noqa: F401 (mailing: a fixture)
from test_logout_code import code, registered, wrong
from test_relay import Person, confirmed, link_in, sent, token_of, with_recovery

ERIN = "erin@example.org"
WEEK = 7 * 24 * 3600


def ask(client, person: Person, address: str = ERIN, signer: Person | None = None, signed: bytes | None = None,
        nonce: str | None = None):
    """The recovery asked for by a computer that has `person`'s key."""
    if nonce is None:
        nonce = client.post("/v1/login/challenge", json={"user_id": person.user_id}).json()["nonce"]
    return client.post("/v1/recovery/start", json={
        "address": address, "user_id": person.user_id, "nonce": nonce,
        "signature": (signer or person).sign(signed if signed is not None else recover_message(nonce, address))})


def poll(client, start):
    return client.post("/v1/recovery/poll", json={k: start.json()[k] for k in ("recovery_id", "poll_token")})


def last_link(client, address: str, count: int) -> str:
    mail = sent(client, "email", address, count)
    assert len(mail) == count, mail
    return link_in(mail[-1])


def approve(client, link: str, **more):
    return client.post("/recover", data={"token": token_of(link), **more}, headers=OWN_PAGE)


def taken_over(client, person: Person, leave: dict) -> None:
    """`person`'s computer writes itself into the list, and signs in."""
    entry = person.device_entry("main", person.device_id, person.device_b64)
    r = client.post("/v1/devices", json={"user_id": person.user_id, "entry": entry, "main_token": leave["main_token"]})
    assert r.status_code == 200 and r.json()["main"] == person.device_id, r.text
    person.login()


def seen(client, seconds_ago: int) -> None:
    """Every device was last connected, and added, so long ago."""
    client.app.state.store._db.execute("UPDATE devices SET last_seen=?, added_at=?",
                                       (int(time.time()) - seconds_ago,) * 2)


def test_the_key_and_the_link_make_a_computer_the_main_device(mailing):
    erin = Person(mailing, "Erin").join()
    confirmed(mailing, erin, ERIN)
    other = erin.elsewhere()
    # Recovery was never turned on: by the address alone, no link is sent.
    assert mailing.post("/v1/recovery/start", json={"address": ERIN}).status_code == 200
    start = ask(mailing, other, " Erin@Example.ORG ")
    assert start.status_code == 200 and start.json()["by_key"] is True, start.text
    link = last_link(mailing, ERIN, 2)              # the address's confirmation, and this one
    assert poll(mailing, start).status_code == 202
    page = mailing.get(link)
    assert page.status_code == 200 and "main device" in page.text and 'name="code"' not in page.text
    assert poll(mailing, start).status_code == 202  # opening it approves nothing
    assert approve(mailing, link).status_code == 200
    leave = poll(mailing, start)
    assert leave.status_code == 200 and leave.json()["user_id"] == erin.user_id
    # What came is the leave, and no key: nobody but the computer has it.
    assert "secret_key" not in leave.json() and leave.json()["by_key"] is True
    assert leave.json()["devices"]["main"] == erin.device_id
    assert poll(mailing, start).status_code == 410                          # once
    taken_over(mailing, other, leave.json())
    # The main device until now is out, and the owner was told.
    assert mailing.get("/v1/profile", headers=erin.auth).status_code == 401
    assert erin.try_login().json()["error"] == "device_removed"
    assert "new main device" in sent(mailing, "email", ERIN, 3)[-1]["subject"]
    assert mailing.get("/v1/profile", headers=other.auth).json()["recovery_enabled"] is False


def test_it_takes_the_key(mailing):
    erin, mallory = Person(mailing, "Erin").join(), Person(mailing, "Mallory").join()
    confirmed(mailing, erin, ERIN)
    assert ask(mailing, erin, signer=mallory).json()["error"] == "invalid_signature"
    nonce = mailing.post("/v1/login/challenge", json={"user_id": erin.user_id}).json()["nonce"]
    # What a sign-in signs is no recovery, and an address goes with its signature.
    assert ask(mailing, erin, nonce=nonce, signed=login_message(nonce, erin.device_id)).status_code == 401
    assert ask(mailing, erin, nonce=nonce).json()["error"] == "invalid_challenge"      # a challenge is good once
    nonce = mailing.post("/v1/login/challenge", json={"user_id": erin.user_id}).json()["nonce"]
    assert ask(mailing, erin, nonce=nonce, signed=recover_message(nonce, "other@example.org")).status_code == 401
    nonce = mailing.post("/v1/login/challenge", json={"user_id": mallory.user_id}).json()["nonce"]
    assert ask(mailing, erin, nonce=nonce).status_code == 401                          # somebody else's challenge
    assert ask(mailing, erin, nonce="x" * 44).status_code == 401
    assert len(sent(mailing, "email", ERIN, 2, timeout=0.5)) == 1                      # no link went out


def test_it_takes_the_confirmed_address_of_that_id(mailing):
    erin, frank = Person(mailing, "Erin").join(), Person(mailing, "Frank").join()
    r = ask(mailing, erin)
    assert r.status_code == 409 and r.json()["error"] == "not_verified"
    mailing.put("/v1/profile", headers=erin.auth, json={"email": ERIN})                # given, not confirmed
    assert ask(mailing, erin).json()["error"] == "not_verified"
    confirmed(mailing, frank, "frank@example.org")
    confirmed(mailing, erin, "erin2@example.org")
    r = ask(mailing, erin, "frank@example.org")
    assert r.status_code == 403 and r.json()["error"] == "other_address"
    assert len(sent(mailing, "email", "frank@example.org", 2, timeout=0.5)) == 1


def test_two_ids_with_one_address_are_told_apart_by_the_key(mailing):
    first, second = Person(mailing, "First").join(), Person(mailing, "Second").join()
    confirmed(mailing, first, ERIN)
    mailing.put("/v1/profile", headers=second.auth, json={"email": ERIN})
    assert mailing.get(last_link(mailing, ERIN, 2)).status_code == 200
    other = second.elsewhere()
    start = ask(mailing, other)
    assert approve(mailing, last_link(mailing, ERIN, 3)).status_code == 200
    leave = poll(mailing, start).json()
    assert leave["user_id"] == second.user_id
    taken_over(mailing, other, leave)
    assert mailing.get("/v1/profile", headers=first.auth).status_code == 200


def test_a_replaced_main_device_does_not_come_back_while_the_id_is_in_use(mailing):
    """The one that was replaced has the key still - and may be the one that
    was stolen, with the owner's mailbox open on it."""
    erin = Person(mailing, "Erin").join()
    confirmed(mailing, erin, ERIN)
    new = erin.elsewhere()
    start = ask(mailing, new)
    approve(mailing, last_link(mailing, ERIN, 2))
    taken_over(mailing, new, poll(mailing, start).json())
    thief = new.elsewhere()                         # another device key, the same key of the ID
    r = ask(mailing, thief)
    assert r.status_code == 409 and r.json()["error"] == "devices_in_use", r.text
    seen(mailing, WEEK - 3600)
    assert ask(mailing, thief).status_code == 409
    # Every device the owner uses counts, not the main one alone - and one that is connected now.
    seen(mailing, WEEK + 60)
    with mailing.websocket_connect("/v1/ws", headers=new.auth):
        assert ask(mailing, thief).status_code == 409
    seen(mailing, WEEK + 60)
    # Nobody uses the ID any more: whoever has the key and the mailbox is its owner.
    assert ask(mailing, thief).status_code == 200


def test_a_linked_device_in_use_keeps_a_replaced_one_out(mailing):
    alice = Holder(mailing, "Alice").join()
    confirmed(mailing, alice, ERIN)
    new = alice.elsewhere()
    start = ask(mailing, new)
    approve(mailing, last_link(mailing, ERIN, 2))
    taken_over(mailing, new, poll(mailing, start).json())
    db, phone = mailing.app.state.store._db, Device()
    seen(mailing, WEEK + 60)
    assert ask(mailing, new).status_code == 200
    db.execute("INSERT INTO devices(user_id, device, public_key, main, added_at, last_seen) VALUES (?,?,?,0,?,?)",
               (alice.user_id, phone.id, phone.public_b64, 1, int(time.time()) - 60))
    assert ask(mailing, new).json()["error"] == "devices_in_use"


def test_an_owner_s_authenticator_is_asked_too(mailing):
    alice = Holder(mailing, "Alice").join()
    confirmed(mailing, alice, ERIN)
    registered(mailing, alice)
    other = alice.elsewhere()
    before = len(sent(mailing, "email", ERIN, 2))   # (the notice about the authenticator is one)
    start = ask(mailing, other)
    link = last_link(mailing, ERIN, before + 1)
    assert 'name="code"' in mailing.get(link).text
    # The link is there, and approves nothing without the code.
    for typed in ({}, {"code": wrong()}):
        page = approve(mailing, link, **typed)
        assert page.status_code == 403 and 'name="code"' in page.text, page.text
        assert poll(mailing, start).status_code == 202
    assert "not the code" in page.text
    assert approve(mailing, link, code=code(1)).status_code == 200          # (the present one was used to register it)
    taken_over(mailing, other, poll(mailing, start).json())


def test_with_recovery_on_the_link_is_enough_and_no_key_is_sent(mailing):
    erin = Person(mailing, "Erin").join()
    with_recovery(mailing, erin, ERIN)
    for turn in range(2):                           # also once the main device was replaced
        start = ask(mailing, erin.elsewhere())
        assert start.status_code == 200, start.text
        assert approve(mailing, last_link(mailing, ERIN, 2 + 2 * turn)).status_code == 200
        leave = poll(mailing, start).json()
        assert "secret_key" not in leave
        other = erin.elsewhere()
        taken_over(mailing, other, leave)
        erin = other
        # (It follows the list on: the next one's entry comes after its own.)
        erin.devices = devices.apply(erin.user_id, erin.public,
                                     erin.device_entry("main", erin.device_id, erin.device_b64), erin.devices)
        sent(mailing, "email", ERIN, 3 + 2 * turn)  # the notice


def test_starting_it_is_rate_limited_per_id(mailing):
    erin = Person(mailing, "Erin").join()
    confirmed(mailing, erin, ERIN)
    # Somebody without the key uses up the address's own limit: the owner's is another.
    for _ in range(6):
        last = mailing.post("/v1/recovery/start", json={"address": ERIN})
    assert last.status_code == 429
    assert [ask(mailing, erin).status_code for _ in range(6)] == [200] * 5 + [429]


def test_it_needs_e_mail_and_no_recovery_key(tmp_path):
    outbox = tmp_path / "outbox.jsonl"
    with TestClient(create_app(Settings(database=str(tmp_path / "a.sqlite3"), outbox=str(outbox)))) as relay:
        relay.outbox = outbox
        erin = Person(relay, "Erin").join()
        confirmed(relay, erin, ERIN)
        assert relay.post("/v1/recovery/start", json={"address": ERIN}).status_code == 503
        other = erin.elsewhere()
        start = ask(relay, other)
        assert start.status_code == 200, start.text
        assert approve(relay, last_link(relay, ERIN, 2)).status_code == 200
        taken_over(relay, other, poll(relay, start).json())
    with TestClient(create_app(Settings(database=str(tmp_path / "b.sqlite3")))) as relay:
        assert ask(relay, Person(relay, "Erin").join()).status_code == 503


def test_a_link_that_could_not_be_sent_is_said(mailing):
    erin = Person(mailing, "Erin").join()
    confirmed(mailing, erin, ERIN)
    other = erin.elsewhere()
    kept = mailing.outbox.read_bytes()
    mailing.outbox.unlink()
    mailing.outbox.mkdir()                                      # nothing can be written there: no e-mail goes out
    r = ask(mailing, other)
    assert r.status_code == 503 and r.json()["error"] == "not_sent"
    # Asked again once it can be: the link comes, and works.
    mailing.outbox.rmdir()
    mailing.outbox.write_bytes(kept)
    start = ask(mailing, other)
    assert start.status_code == 200, start.text
    assert approve(mailing, last_link(mailing, ERIN, 2)).status_code == 200
    taken_over(mailing, other, poll(mailing, start).json())


def test_the_quiet_time_is_a_setting(monkeypatch):
    assert Settings.from_environment().key_recovery_quiet_seconds == WEEK
    monkeypatch.setenv("CHATCUBE_RELAY_KEY_RECOVERY_QUIET", "86400")
    assert Settings.from_environment().key_recovery_quiet_seconds == 86400
