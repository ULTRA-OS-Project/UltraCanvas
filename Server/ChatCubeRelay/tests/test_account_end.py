"""Relay 1.18: the terms an owner accepted, deleting an ID - in ChatCube and
through an e-mailed link -, reports, and what the operator does about them."""

from __future__ import annotations

import base64
import os
import re
import time

import pytest
from fastapi.testclient import TestClient
from starlette.websockets import WebSocketDisconnect

from chatcube_relay import moderate
from chatcube_relay.app import create_app, version_key
from chatcube_relay.config import Settings
from chatcube_relay.identity import decode_b64, delete_message, verify
from chatcube_relay.notify import Notifier

from test_logout_code import KEY, code, registered, wrong
from test_relay import Person, client, confirmed, link_in, sent, token_of, with_recovery  # noqa: F401 (client)


@pytest.fixture
def relay(tmp_path):
    """A relay that sends e-mail (to an outbox file), offers recovery, and
    looks for blocked IDs all the time."""
    outbox = tmp_path / "outbox.jsonl"
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(outbox), blocked_check_seconds=0.05,
                        recovery_key=base64.b64encode(os.urandom(32)).decode(), reports_to="abuse@example.org",
                        support_address="support@example.org")
    with TestClient(create_app(settings)) as c:
        c.outbox, c.settings = outbox, settings
        yield c


def delete(client, person: Person, signed_by: Person | None = None, **more):
    nonce = client.post("/v1/login/challenge", json={"user_id": person.user_id}).json()["nonce"]
    return client.post("/v1/account/delete", headers=person.auth, json={
        "nonce": nonce, "signature": (signed_by or person).sign(delete_message(nonce, person.user_id)), **more})


def where_named(client, what: str) -> set[str]:
    """Every table and column that holds `what`, anywhere in it."""
    db = client.app.state.store._db
    found = set()
    for (table,) in db.execute("SELECT name FROM sqlite_master WHERE type='table'").fetchall():
        for row in db.execute(f"SELECT * FROM {table}").fetchall():
            for column in row.keys():
                value = row[column]
                if isinstance(value, bytes):
                    value = value.decode("latin-1")
                if what in str(value):
                    found.add(f"{table}.{column}")
    return found


# ---- the terms of service ----------------------------------------------------------------

def test_the_accepted_terms_are_kept_and_never_go_back(relay):
    alice = Person(relay, "Alice").join()
    assert alice.try_login().json()["terms"] == ""
    assert relay.put("/v1/terms", json={"version": "1.0"}).status_code == 401
    assert relay.put("/v1/terms", headers=alice.auth, json={"version": "1.2"}).json() == {"terms": "1.2"}
    # An older ChatCube knows an older version: it does not take the newer one's place.
    assert relay.put("/v1/terms", headers=alice.auth, json={"version": "1.1"}).json() == {"terms": "1.2"}
    assert relay.put("/v1/terms", headers=alice.auth, json={"version": "1.10"}).json() == {"terms": "1.10"}
    assert alice.try_login().json()["terms"] == "1.10"
    for wrong_one in ("", "one", "1.", "1.0; DROP", "1.2.3.4.5"):
        assert relay.put("/v1/terms", headers=alice.auth, json={"version": wrong_one}).status_code == 422
    row = relay.app.state.store._db.execute("SELECT terms_at FROM users").fetchone()
    assert abs(row["terms_at"] - time.time()) < 10
    assert version_key("1.9") < version_key("1.10") and version_key("1") == version_key("1.0") > version_key("0.1")
    assert version_key("") < version_key("0.1")


# ---- deleting an ID ------------------------------------------------------------------------

def test_a_deleted_id_leaves_nothing_behind(relay):
    alice = Person(relay, "Alice Wonder").join(requests=True)
    bob = Person(relay, "Bob").join()
    for one, other in ((alice, bob), (bob, alice)):
        assert one.add(other).status_code == 200
    with_recovery(relay, alice, "alice@example.org")
    registered(relay, alice)
    relay.put("/v1/profile", headers=alice.auth, json={"phone": "+49 151 23456789"})
    relay.put("/v1/terms", headers=alice.auth, json={"version": "1.0"})
    # Her account pays for a plan (relay 1.19's plans, which name the ID too).
    relay.app.state.store.put_plan(alice.user_id, "account-1", int(time.time()) + 1000)
    assert alice.write(bob, "m1").status_code == 200 and bob.write(alice, "m2").status_code == 200
    carol = Person(relay, "Carol").join()
    relay.put("/v1/blocks/" + carol.user_id, headers=alice.auth)
    relay.put("/v1/blocks/" + alice.user_id, headers=carol.auth)
    both = relay.post("/v1/groups", headers=alice.auth, json={"title": "Both", "members": [bob.user_id]}).json()
    alone = relay.post("/v1/groups", headers=alice.auth, json={"title": "Alone", "members": []}).json()
    relay.post("/v1/reports", headers=alice.auth, json={"user_id": carol.user_id, "reason": "fraud"})
    assert alice.write(carol, "m3").status_code == 200
    held = where_named(relay, alice.user_id)
    assert {"users.user_id", "contacts.owner", "contacts.contact", "blocks.owner", "blocks.blocked", "escrow.user_id",
            "devices.user_id", "sends.key", "reports.reporter", "messages.recipient", "plans.user_id"} <= held

    r = delete(relay, alice, code=code(1))
    assert r.status_code == 200 and r.json() == {"status": "deleted", "user_id": alice.user_id}, r.text
    # Only that it was deleted, and that a group others are in had this owner.
    assert where_named(relay, alice.user_id) == {"deleted_ids.user_id", "groups.owner"}
    for personal in ("Alice Wonder", "alice@example.org", "23456789", "Alone"):
        assert where_named(relay, personal) == set(), personal
    # Bob is told that she is gone where he looks for her, and has the group still.
    assert [c for c in relay.get("/v1/contacts", headers=bob.auth).json()["contacts"]] == []
    groups = relay.get("/v1/groups", headers=bob.auth).json()["groups"]
    assert [g["title"] for g in groups] == ["Both"] and groups[0]["members"] == [bob.user_id]
    assert groups[0]["revision"] > both["revision"]
    assert relay.get("/v1/groups/" + alone["group_id"], headers=bob.auth).status_code == 404
    gone = bob.write(alice, "m4")
    assert gone.status_code == 404 and gone.json()["error_description"] == "This ChatCube ID was deleted"
    told = sent(relay, "email", "alice@example.org", 4)
    assert told[-1]["subject"] == "ChatCube: your ID was deleted"


def test_a_deleted_id_stays_deleted_and_shows_who_said_so(relay):
    alice = Person(relay, "Alice").join()
    assert delete(relay, alice).status_code == 200
    # Its sign-in is over, and no device brings it back.
    assert relay.get("/v1/profile", headers=alice.auth).status_code == 401
    again = alice.register()
    assert again.status_code == 410 and again.json()["error"] == "id_deleted"
    asked = relay.post("/v1/login/challenge", json={"user_id": alice.user_id})
    assert asked.status_code == 410
    shown = asked.json()["deletion"]
    # What its key signed, so that another device of it need not take the relay's word.
    assert shown["user_id"] == alice.user_id
    assert verify(alice.public, delete_message(shown["nonce"], alice.user_id), decode_b64(shown["signature"]))


def test_only_the_ids_key_on_its_main_device_deletes(relay):
    alice = Person(relay, "Alice").join()
    eve = Person(relay, "Eve").join()
    # Another key; a challenge used twice; a challenge of somebody else's.
    assert delete(relay, alice, signed_by=eve).status_code == 403
    nonce = relay.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
    body = {"nonce": nonce, "signature": alice.sign(delete_message(nonce, alice.user_id))}
    assert relay.post("/v1/account/delete", headers=eve.auth, json=body).status_code == 401
    assert relay.post("/v1/account/delete", headers=alice.auth, json=body).status_code == 401     # spent by that try
    assert relay.post("/v1/account/delete", json=body).status_code == 401
    assert relay.get("/v1/profile", headers=alice.auth).status_code == 200


def test_a_linked_device_does_not_delete_the_id(relay):
    from test_logout import owner_with_phone
    alice, _phone, as_phone = owner_with_phone(relay)
    nonce = relay.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
    r = relay.post("/v1/account/delete", headers=as_phone,
                   json={"nonce": nonce, "signature": alice.sign(delete_message(nonce, alice.user_id))})
    assert r.status_code == 403 and r.json()["error"] == "not_main"


def test_with_an_authenticator_deleting_takes_its_code(relay):
    alice = Person(relay, "Alice").join()
    registered(relay, alice)
    assert delete(relay, alice).json()["error"] == "code_required"
    assert delete(relay, alice, code=wrong()).json()["error"] == "wrong_code"
    assert delete(relay, alice, code=code(1)).status_code == 200


def test_every_connection_of_a_deleted_id_ends(relay):
    alice = Person(relay, "Alice").join()
    bob = Person(relay, "Bob").join()
    alice.add(bob), bob.add(alice)
    with relay.websocket_connect("/v1/ws", headers=bob.auth) as his:
        assert his.receive_json()["type"] == "hello"
        with relay.websocket_connect("/v1/ws", headers=alice.auth) as hers:
            assert hers.receive_json()["type"] == "hello"
            assert his.receive_json() == {"type": "presence", "from": alice.user_id, "status": "online"}
            assert delete(relay, alice).status_code == 200
            with pytest.raises(WebSocketDisconnect):
                hers.receive_json()
        assert his.receive_json() == {"type": "presence", "from": alice.user_id, "status": "offline"}


def test_a_public_group_without_its_owner_takes_nobody_new(client):
    alice, bob, eve = (Person(client, n).join() for n in ("Alice", "Bob", "Eve"))
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "Lounge", "members": []}).json()
    path = "/v1/groups/" + g["group_id"]
    client.put(path + "/public", headers=alice.auth, json={"public": True})
    assert client.post(path + "/join", headers=bob.auth).status_code == 200
    assert delete(client, alice).status_code == 200
    assert client.get("/v1/public-groups", headers=eve.auth).json()["groups"] == []
    refused = client.post(path + "/join", headers=eve.auth)
    assert refused.status_code == 403 and refused.json()["error"] == "group_closed"
    # Who is in it stays, and can leave - the last one takes the group with them.
    assert client.get(path, headers=bob.auth).status_code == 200
    assert delete(client, bob).status_code == 200
    assert client.app.state.store.get_group(g["group_id"]) is None


# ---- deleting it without ChatCube -------------------------------------------------------------

def test_the_page_deletes_an_id_through_a_link(relay):
    alice = Person(relay, "Alice <b>").join()
    confirmed(relay, alice, "alice@example.org")
    page = relay.get("/delete-id")
    assert page.status_code == 200 and 'name="email"' in page.text
    # The same page for an address nobody has.
    nobody = relay.post("/delete-id", data={"email": "nobody@example.org"})
    asked = relay.post("/delete-id", data={"email": " Alice@Example.org "})
    assert nobody.status_code == asked.status_code == 200 and nobody.text == asked.text
    link = link_in(sent(relay, "email", "alice@example.org", 2)[-1])
    # Opening it only asks.
    ask = relay.get(link)
    assert ask.status_code == 200 and "Alice &lt;b&gt;" in ask.text and "<b>?" not in ask.text
    assert relay.get("/v1/profile", headers=alice.auth).status_code == 200
    # From another site: not taken.
    forged = relay.post("/delete-id", data={"token": token_of(link)}, headers={"Origin": "https://evil.example"})
    assert forged.status_code == 403
    done = relay.post("/delete-id", data={"token": token_of(link)})
    assert done.status_code == 200 and "is deleted" in done.text
    assert relay.post("/delete-id", data={"token": token_of(link)}).status_code == 410
    assert relay.get(link).status_code == 410
    # Nothing the ID's key signed: a device is told, and forgets nothing on that alone.
    shown = relay.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["deletion"]
    assert shown["signature"] == "" and shown["nonce"] == ""


def test_a_link_to_an_address_that_changed_deletes_nothing(relay):
    alice = Person(relay, "Alice").join()
    confirmed(relay, alice, "alice@example.org")
    relay.post("/delete-id", data={"email": "alice@example.org"})
    link = link_in(sent(relay, "email", "alice@example.org", 2)[-1])
    confirmed(relay, alice, "new@example.org")
    assert relay.get(link).status_code == 410
    assert relay.post("/delete-id", data={"token": token_of(link)}).status_code == 410
    assert relay.get("/v1/profile", headers=alice.auth).status_code == 200


def test_the_page_asks_for_the_authenticators_code(relay):
    alice = Person(relay, "Alice").join()
    confirmed(relay, alice, "alice@example.org")
    registered(relay, alice)
    relay.post("/delete-id", data={"email": "alice@example.org"})
    # (Registering the authenticator sends a notice too, in no set order.)
    mails = sent(relay, "email", "alice@example.org", 3)
    link = link_in(next(m for m in mails if "/delete-id?" in m["text"]))
    assert 'name="code"' in relay.get(link).text
    refused = relay.post("/delete-id", data={"token": token_of(link), "code": wrong()})
    assert refused.status_code == 403 and "not the code" in refused.text
    assert relay.post("/delete-id", data={"token": token_of(link), "code": code(1)}).status_code == 200


def test_links_to_delete_are_limited_and_addresses_checked(relay):
    for _ in range(5):
        assert relay.post("/delete-id", data={"email": "nobody@example.org"}).status_code == 200
    assert relay.post("/delete-id", data={"email": "nobody@example.org"}).status_code == 429
    for no_address in ("", "alice", "a@b", "x" * 300 + "@example.org"):
        assert relay.post("/delete-id", data={"email": no_address}).status_code == 400


def test_a_relay_that_sends_no_mail_says_how_it_is_done(client):
    page = client.get("/delete-id")
    assert page.status_code == 200 and "main device" in page.text and "<form" not in page.text


# ---- reports ------------------------------------------------------------------------------------

def report(client, who: Person, **body):
    return client.post("/v1/reports", headers=who.auth, json=body)


def test_a_report_reaches_the_operator(relay):
    alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
    r = report(relay, alice, user_id=bob.user_id, reason="violence", note=" He threatens me. ", messages=[
        {"message_id": "m1", "sender": bob.user_id, "at": 1_790_000_000_000, "text": "I will find you"},
        {"message_id": "m2", "sender": bob.user_id, "at": 1_790_000_001_000, "kind": "image", "text": ""}])
    assert r.status_code == 201, r.text
    number = r.json()["report_id"]
    assert re.fullmatch(r"R-[2-9A-HJ-NP-Z]{8}", number)
    # Told by e-mail that there is one - and which kind, but nothing it says.
    told = sent(relay, "email", "abuse@example.org")
    assert len(told) == 1 and told[0]["subject"].startswith("URGENT - ") and number in told[0]["text"]
    for private in ("find you", "threatens", bob.user_id, alice.user_id, "Bob"):
        assert private not in told[0]["text"] + told[0]["subject"]

    do = moderate.Moderation(relay.app.state.store, Notifier(relay.settings), relay.settings)
    assert len(do.list()) == 1 and number in do.list()[0] and "[URGENT]" in do.list()[0] and "(Bob)" in do.list()[0]
    shown = "\n".join(do.show(number))
    for part in ("I will find you", "He threatens me.", "(Alice)", "(Bob)", "[image]", "Reported before: 0"):
        assert part in shown, shown
    # He is not told.
    assert relay.get("/v1/messages", headers=bob.auth).json()["messages"] == []


def test_a_report_says_what_it_is_about(relay):
    alice, bob, eve = (Person(relay, n).join() for n in ("Alice", "Bob", "Eve"))
    assert relay.post("/v1/reports", json={"user_id": bob.user_id, "reason": "hate"}).status_code == 401
    for body, error in (({"user_id": bob.user_id, "reason": "ugly"}, "unknown_reason"),
                        ({"user_id": bob.user_id, "reason": "other", "note": "  "}, "note_required"),
                        ({"reason": "hate"}, "invalid_request"),
                        ({"user_id": alice.user_id, "reason": "hate"}, "invalid_request"),
                        ({"user_id": "0" * 32, "reason": "hate"}, "unknown_user"),
                        ({"group_id": "nowhere", "reason": "hate"}, "unknown_group")):
        assert report(relay, alice, **body).json()["error"] == error, body
    # A private group: by its members alone. A public one: by anyone.
    alice.add(bob), bob.add(alice)
    g = relay.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [bob.user_id]}).json()
    assert report(relay, bob, group_id=g["group_id"], reason="hate").status_code == 201
    assert report(relay, eve, group_id=g["group_id"], reason="hate").status_code == 404
    relay.put(f"/v1/groups/{g['group_id']}/public", headers=alice.auth, json={"public": True})
    assert report(relay, eve, group_id=g["group_id"], reason="hate").status_code == 201
    # Not without bound.
    too_long = [{"text": "x"}] * 21
    assert report(relay, eve, user_id=bob.user_id, reason="hate", messages=too_long).status_code == 422
    assert report(relay, eve, user_id=bob.user_id, reason="hate", messages=[{"text": "x" * 4001}]).status_code == 422
    for _ in range(relay.settings.reports_per_day - 1):
        assert report(relay, eve, user_id=bob.user_id, reason="fraud").status_code == 201
    assert report(relay, eve, user_id=bob.user_id, reason="fraud").status_code == 429


def test_a_reports_reporter_and_reported_may_delete_their_ids(relay):
    alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
    number = report(relay, alice, user_id=bob.user_id, reason="fraud").json()["report_id"]
    assert delete(relay, alice).status_code == 200 and delete(relay, bob).status_code == 200
    do = moderate.Moderation(relay.app.state.store, Notifier(relay.settings), relay.settings)
    shown = "\n".join(do.show(number))
    assert "deleted their ID since" in shown and "(deleted)" in shown and alice.user_id not in shown


def test_a_decided_report_is_deleted_after_a_while(relay):
    alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
    store = relay.app.state.store
    first, second = (report(relay, alice, user_id=bob.user_id, reason="fraud").json()["report_id"] for _ in range(2))
    assert store.decide_report(first, "dismissed", "") and not store.decide_report(first, "ID blocked", "")
    store.prune(1000)
    assert store.get_report(first)
    store._db.execute("UPDATE reports SET decided_at=decided_at-2000")
    assert store.prune(1000)["reports"] == 1
    assert store.get_report(first) is None and store.get_report(second)


# ---- what the operator does ----------------------------------------------------------------------

def run(relay, capsys, *arguments: str) -> str:
    assert moderate.main(list(arguments), relay.settings) == 0
    return capsys.readouterr().out


def test_a_blocked_id_is_let_in_no_more_until_it_is(relay, capsys):
    alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
    confirmed(relay, alice, "alice@example.org")
    confirmed(relay, bob, "bob@example.org")
    number = report(relay, alice, user_id=bob.user_id, reason="drugs-weapons", note="Sells pills").json()["report_id"]
    assert number in run(relay, capsys, "reports")
    with relay.websocket_connect("/v1/ws", headers=bob.auth) as his:
        assert his.receive_json()["type"] == "hello"
        # A program of its own, on the same database.
        out = run(relay, capsys, "block", bob.user_id, "--why", "you sold drugs, against section 7.2 of the terms")
        assert "told by e-mail" in out and f"{number}: ID blocked." in out
        with pytest.raises(WebSocketDisconnect):
            his.receive_json()
    assert relay.get("/v1/profile", headers=bob.auth).status_code == 401
    refused = bob.try_login()
    assert refused.status_code == 403 and refused.json()["error"] == "id_blocked"
    assert "you sold drugs" in refused.json()["error_description"]
    assert "support@example.org" in refused.json()["error_description"]
    assert "you sold drugs" in sent(relay, "email", "bob@example.org", 2)[-1]["text"]
    answered = sent(relay, "email", "alice@example.org", 2)[-1]
    assert number in answered["subject"] and "was blocked" in answered["text"]
    assert bob.user_id not in answered["text"] and "Bob" not in answered["text"]
    assert "No reports are waiting." in run(relay, capsys, "reports")
    assert "ID blocked" in run(relay, capsys, "reports", "--all")
    assert bob.user_id in run(relay, capsys, "blocked")

    # Blocked, the ID can be deleted all the same - and is not made anew.
    assert "let in again" in run(relay, capsys, "unblock", bob.user_id)
    assert bob.try_login().status_code == 200
    run(relay, capsys, "block", bob.user_id, "--why", "again")
    relay.post("/delete-id", data={"email": "bob@example.org"})
    link = link_in(sent(relay, "email", "bob@example.org", 5)[-1])
    assert relay.post("/delete-id", data={"token": token_of(link)}).status_code == 200
    assert bob.register().status_code == 410


def test_a_dismissed_report_is_answered(relay, capsys):
    alice, bob = Person(relay, "Alice").join(), Person(relay, "Bob").join()
    confirmed(relay, alice, "alice@example.org")
    number = report(relay, alice, user_id=bob.user_id, reason="fraud").json()["report_id"]
    assert f"{number}: dismissed." in run(relay, capsys, "dismiss", number, "--why", "He is your own second ID.")
    assert "He is your own second ID." in sent(relay, "email", "alice@example.org", 2)[-1]["text"]
    assert "decided already" in run(relay, capsys, "dismiss", number)
    assert "No report" in run(relay, capsys, "show", "R-NOTHING2")
    assert "No ID" in run(relay, capsys, "block", "0" * 32, "--why", "x")
    assert "is not blocked" in run(relay, capsys, "unblock", bob.user_id)


def test_a_closed_group_carries_nothing(relay, capsys):
    alice, bob, eve = (Person(relay, n).join() for n in ("Alice", "Bob", "Eve"))
    g = relay.post("/v1/groups", headers=alice.auth, json={"title": "Market", "members": []}).json()
    path = "/v1/groups/" + g["group_id"]
    relay.put(path + "/public", headers=alice.auth, json={"public": True})
    relay.post(path + "/join", headers=bob.auth)
    number = report(relay, eve, group_id=g["group_id"], reason="drugs-weapons").json()["report_id"]
    assert f"{number}: group closed." in run(relay, capsys, "close-group", g["group_id"], "--why", "weapons were sold")

    from test_relay import main_of
    def post():
        return relay.post("/v1/messages", headers=bob.auth, json={"messages": [
            {"to": alice.user_id, "device": main_of(alice.user_id), "message_id": "x1",
             "conversation": "group:" + g["group_id"], "envelope": "E"}]})
    refused = post()
    assert refused.status_code == 403 and refused.json()["error"] == "group_closed"
    assert "weapons were sold" in refused.json()["error_description"]
    assert relay.get("/v1/public-groups", headers=eve.auth).json()["groups"] == []
    assert relay.post(path + "/join", headers=eve.auth).status_code == 403
    assert relay.delete(f"{path}/members/{bob.user_id}", headers=bob.auth).status_code == 200      # leaving works
    assert "is open again" in run(relay, capsys, "open-group", g["group_id"])
    assert relay.post(path + "/join", headers=bob.auth).status_code == 200 and post().status_code == 200
