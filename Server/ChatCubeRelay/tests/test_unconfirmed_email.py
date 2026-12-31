"""Relay 1.20: an ID chats once its e-mail address is confirmed - and the
e-mails that get it there, and that bring it back, go to an address that was
never confirmed as well."""

from __future__ import annotations

import time

import pytest
from fastapi.testclient import TestClient

from chatcube_relay.app import create_app
from chatcube_relay.config import Settings

from test_devices import Device, signed_in
from test_logout import mailing  # noqa: F401 (a fixture)
from test_recovery_with_key import approve, ask, poll, taken_over
from test_relay import Person, chatting, link_in, main_of, secret_of, sent, signed_group, state_of, with_recovery

ERIN = "erin@example.org"


def given(client, person: Person, email: str = ERIN) -> str:
    """`email` given and not confirmed: the path of the link that would."""
    r = client.put("/v1/profile", headers=person.auth, json={"email": email})
    assert r.status_code == 200 and r.json()["sent"] == ["email"] and not r.json()["email_verified"], r.text
    return link_in(sent(client, "email", email)[-1])


def refused(answer) -> str:
    assert answer.status_code == 403, answer.text
    assert answer.json()["error"] == "email_not_confirmed", answer.text
    return answer.json()["error_description"]


def frames_until(socket, kind: str) -> dict:
    for _ in range(10):
        frame = socket.receive_json()
        if frame["type"] == kind:
            return frame
    raise AssertionError("no " + kind)


# ---- no chat before the address is confirmed ------------------------------------------------

def test_an_id_chats_once_its_address_is_confirmed(mailing):
    bob, erin = chatting(mailing, "Bob"), Person(mailing, "Erin").join()
    assert bob.add(erin).status_code == 200
    # Without an address, and with one that was given and not confirmed.
    assert erin.try_login().json()["waits_for_email"] is True
    assert "no e-mail address" in refused(erin.write(bob, "m0"))
    link = given(mailing, erin)
    for answer in (erin.write(bob, "m1"), erin.add(bob),
                   mailing.post("/v1/groups", headers=erin.auth, json={"title": "Mine", "members": []})):
        assert "open the link" in refused(answer)
    assert mailing.get("/v1/messages", headers=bob.auth).json()["messages"] == []
    # What others send is not lost, and the way out of it stays open.
    assert bob.write(erin, "m2").status_code == 200
    assert len(mailing.get("/v1/messages", headers=erin.auth).json()["messages"]) == 1
    assert mailing.get("/v1/profile", headers=erin.auth).json()["waits_for_email"] is True
    assert mailing.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "email"}).status_code == 200
    assert mailing.get(link).status_code == 410                         # the newer link is the one that counts
    page = mailing.get(link_in(sent(mailing, "email", ERIN, 2)[-1]))
    assert page.status_code == 200 and "You can chat now" in page.text
    assert mailing.get("/v1/profile", headers=erin.auth).json()["waits_for_email"] is False
    assert erin.try_login().json()["waits_for_email"] is False
    assert erin.add(bob).status_code == 200 and erin.write(bob, "m3").status_code == 200
    assert len(mailing.get("/v1/messages", headers=bob.auth).json()["messages"]) == 1


def test_the_e_mail_and_the_refusal_say_so(mailing):
    erin = Person(mailing, "Erin").join()
    given(mailing, erin)
    assert "Until then you cannot write to anyone" in sent(mailing, "email", ERIN)[-1]["text"]


def test_groups_wait_too_and_leaving_one_does_not(mailing):
    alice, erin = chatting(mailing, "Alice"), chatting(mailing, "Erin")
    alice.add(erin), erin.add(alice)
    lounge = mailing.post("/v1/groups", headers=alice.auth, json={"title": "Lounge", "members": []}).json()["group_id"]
    mailing.put(f"/v1/groups/{lounge}/public", headers=alice.auth, json={"public": True})
    own = mailing.post("/v1/groups", headers=erin.auth, json={"title": "Own", "members": []}).json()["group_id"]
    team = mailing.post("/v1/groups", headers=alice.auth,
                        json={"title": "Team", "members": [erin.user_id]}).json()["group_id"]
    # A changed address is one nobody confirmed.
    given(mailing, erin)
    refused(mailing.post(f"/v1/groups/{lounge}/join", headers=erin.auth))
    refused(mailing.patch(f"/v1/groups/{team}", headers=erin.auth, json={"title": "Mine"}))
    refused(mailing.post(f"/v1/groups/{own}/members", headers=erin.auth, json={"user_id": alice.user_id}))
    refused(mailing.put(f"/v1/groups/{own}/public", headers=erin.auth, json={"public": True}))
    assert mailing.delete(f"/v1/groups/{team}/members/{erin.user_id}", headers=erin.auth).status_code == 200
    assert mailing.put("/v1/blocks/" + alice.user_id, headers=erin.auth).status_code == 200


def test_the_signed_list_of_a_group_waits_too(mailing):
    alice, bob, erin = (chatting(mailing, n) for n in ("Alice", "Bob", "Erin"))
    for one, other in ((alice, erin), (erin, alice), (bob, erin), (erin, bob)):
        one.add(other)
    gid = signed_group(mailing, alice, erin)["group_id"]
    given(mailing, erin)

    def post(action: str, subject: str = ""):
        return mailing.post(f"/v1/groups/{gid}/log", headers=erin.auth,
                            json={"entry": erin.entry(gid, state_of(mailing, alice, gid), action, subject)})
    refused(post("add", bob.user_id))
    assert post("leave").status_code == 200                 # out of it at any time


def test_its_own_devices_are_no_chat(mailing):
    erin, phone = Person(mailing, "Erin").join(requests=True), Device()
    given(mailing, erin)
    entry = erin.device_entry("add", phone.id, phone.public_b64)
    assert mailing.post("/v1/devices", headers=erin.auth, json={"entry": entry}).status_code in (200, 201)
    copy = {"to": erin.user_id, "device": phone.id, "message_id": "c-1", "conversation": "direct", "envelope": "E"}
    r = mailing.post("/v1/messages", headers=erin.auth, json={"messages": [copy]})
    assert r.status_code == 200 and r.json()["accepted"][0]["id"], r.text
    bob = chatting(mailing, "Bob")
    other = {"to": bob.user_id, "device": main_of(bob.user_id), "message_id": "m-1", "conversation": "direct",
             "envelope": "E"}
    refused(mailing.post("/v1/messages", headers=erin.auth, json={"messages": [copy, other]}))
    assert mailing.get("/v1/messages", headers=signed_in(mailing, erin.user_id, phone)).status_code == 200


def test_typing_and_calls_wait_and_the_open_connection_is_told(mailing):
    bob, erin = chatting(mailing, "Bob"), chatting(mailing, "Erin")
    bob.add(erin), erin.add(bob)
    with mailing.websocket_connect("/v1/ws", headers=erin.auth) as hers:
        assert hers.receive_json()["waits_for_email"] is False
        link = given(mailing, erin)
        assert frames_until(hers, "profile.update") == {"type": "profile.update", "waits_for_email": True}
        with mailing.websocket_connect("/v1/ws", headers=bob.auth) as his:
            assert his.receive_json()["waits_for_email"] is False
            hers.send_json({"type": "typing", "to": bob.user_id, "conversation": "direct", "typing": True})
            hers.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s1", "payload": "x"})
            assert frames_until(hers, "signal.undeliverable")["session"] == "s1"
            # Nor does anybody call an ID that could not answer.
            his.send_json({"type": "signal", "to": erin.user_id, "kind": "offer", "session": "s0", "payload": "x"})
            assert frames_until(his, "signal.undeliverable")["session"] == "s0"
            # The link is opened in a browser: the ChatCube that waits is told, and nothing was kept for Bob.
            assert mailing.get(link).status_code == 200
            assert frames_until(hers, "profile.update")["waits_for_email"] is False
            hers.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s2", "payload": "x"})
            assert his.receive_json()["session"] == "s2"


@pytest.mark.parametrize("settings", [{}, {"outbox": "o", "require_email": False}])
def test_a_relay_that_sends_no_e_mail_or_was_told_not_to_asks_for_none(tmp_path, settings):
    if "outbox" in settings:
        settings = {**settings, "outbox": str(tmp_path / "outbox.jsonl")}
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3"), **settings))) as relay:
        alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
        assert alice.try_login().json()["waits_for_email"] is False
        assert alice.add(bob).status_code == 200 and alice.write(bob, "m1").status_code == 200


def test_the_setting(monkeypatch):
    for value, on in (("0", False), ("no", False), ("Off", False), ("", True), ("1", True)):
        monkeypatch.setenv("CHATCUBE_RELAY_REQUIRE_EMAIL", value)
        assert Settings.from_environment().require_email is on, value
    monkeypatch.delenv("CHATCUBE_RELAY_REQUIRE_EMAIL")
    assert Settings.from_environment().require_email is True


# ---- the e-mails to an address that was never confirmed ---------------------------------------

def test_with_the_key_the_link_goes_to_the_address_that_was_given(mailing):
    """The device that has the ID's key is on its list no more, and the
    address was never confirmed: there was no way back in."""
    erin = Person(mailing, "Erin").join()
    given(mailing, erin)
    other = erin.elsewhere()
    assert ask(mailing, other, "mallory@example.org").json()["error"] == "other_address"
    start = ask(mailing, other)
    assert start.status_code == 200, start.text
    link = link_in(sent(mailing, "email", ERIN, 2)[-1])
    assert approve(mailing, link).status_code == 200
    taken_over(mailing, other, poll(mailing, start).json())
    # The link was opened in that mailbox: the address is confirmed with it.
    profile = mailing.get("/v1/profile", headers=other.auth).json()
    assert profile["email_verified"] is True and profile["waits_for_email"] is False


def recover(client, address: str):
    return client.post("/v1/recovery/start", json={"address": address})


def test_an_address_changed_and_not_confirmed_still_recovers(mailing):
    erin = Person(mailing, "Erin").join()
    with_recovery(mailing, erin, "old@example.org")
    given(mailing, erin)
    start = recover(mailing, ERIN)
    mail = sent(mailing, "email", ERIN, 2)[-1]
    assert "recover" in mail["subject"] and '"Erin" (' + erin.user_id in mail["text"]
    assert approve(mailing, link_in(mail)).status_code == 200
    back = poll(mailing, start)
    assert back.status_code == 200 and back.json()["secret_key"] == secret_of(erin)
    assert mailing.app.state.store.get_contacts(erin.user_id).email_verified is True


def test_a_link_to_an_address_that_was_changed_since_is_dead(mailing):
    erin = Person(mailing, "Erin").join()
    with_recovery(mailing, erin, "old@example.org")
    given(mailing, erin, "tpyo@example.org")
    recover(mailing, "tpyo@example.org")
    link = link_in(sent(mailing, "email", "tpyo@example.org", 2)[-1])
    given(mailing, erin)                                    # the owner saw the slip, and put it right
    assert mailing.get(link).status_code == 410 and approve(mailing, link).status_code == 410


def test_without_a_recovery_copy_the_owner_is_told_and_can_confirm(mailing):
    erin = Person(mailing, "Erin").join()
    first = given(mailing, erin)
    unknown, known = recover(mailing, "nobody@example.org"), recover(mailing, ERIN)
    # Whoever asks sees no difference.
    assert unknown.status_code == known.status_code == 200 and set(unknown.json()) == set(known.json())
    assert sent(mailing, "email", "nobody@example.org", timeout=0.3) == []
    mail = sent(mailing, "email", ERIN, 2)[-1]
    assert "recovery is not turned on" in mail["text"] and erin.user_id in mail["text"]
    assert poll(mailing, known).status_code == 202
    assert mailing.get(first).status_code == 410            # the newest link is the one that works
    assert "is confirmed" in mailing.get(link_in(mail)).text
    assert mailing.get("/v1/profile", headers=erin.auth).json()["waits_for_email"] is False
    assert poll(mailing, known).status_code == 202          # and that gave nobody the ID


def test_being_asked_for_uses_up_none_of_the_owners_links(mailing):
    erin = Person(mailing, "Erin").join()
    given(mailing, erin)
    while recover(mailing, ERIN).status_code == 200:
        pass
    for _ in range(4):                                      # five an hour, and the first went out above
        assert mailing.post("/v1/profile/verify/resend", headers=erin.auth,
                            json={"channel": "email"}).status_code == 200


def test_an_id_that_confirmed_the_address_comes_first(mailing):
    """Whoever writes somebody's address into their own ID takes nothing
    from the owner of it."""
    erin, mallory = Person(mailing, "Erin").join(), Person(mailing, "Mallory").join()
    with_recovery(mailing, erin, ERIN)
    with_recovery(mailing, mallory, "mallory@example.org")
    given(mailing, mallory)
    start = recover(mailing, ERIN)
    mail = sent(mailing, "email", ERIN, 3)[-1]
    assert "Mallory" not in mail["text"]
    approve(mailing, link_in(mail))
    assert poll(mailing, start).json()["user_id"] == erin.user_id
    # Also when hers keeps no recovery copy: then nothing is sent, as before.
    mailing.app.state.store.remove_escrow(erin.user_id)
    before = len(sent(mailing, "email", ERIN, 5, timeout=0.3))
    recover(mailing, ERIN)
    assert len(sent(mailing, "email", ERIN, before + 1, timeout=0.5)) == before


def test_of_several_unconfirmed_ids_one_with_a_copy_then_the_last_used(mailing):
    store = mailing.app.state.store
    first, second, third = (Person(mailing, n).join() for n in ("First", "Second", "Third"))
    assert store.find_unconfirmed(ERIN) is None and store.find_unconfirmed("") is None
    for i, person in enumerate((first, second, third)):
        given(mailing, person)
        store._db.execute("UPDATE recovery SET updated_at=? WHERE user_id=?", (int(time.time()) - 30 + i, person.user_id))
    assert store.find_unconfirmed(" ERIN@example.org") == third.user_id
    store.put_escrow(first.user_id, b"n", b"s")
    assert store.find_unconfirmed(ERIN) == first.user_id
    store.mark_verified(first.user_id, "email")
    assert store.find_unconfirmed(ERIN) == third.user_id
