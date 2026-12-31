"""What an SMS costs (relay 1.19): a phone number is confirmed only for an ID
whose owner pays for a plan - the store's portal says so in a pass - few codes
go to one number and for one account, all of a day together have an end, and
an ID recovered by the link texted to its number is handed over a day later,
which its owner can stop meanwhile."""

from __future__ import annotations

import base64
import json
import os
import sqlite3
import time

import pytest
from cryptography.hazmat.primitives.asymmetric import rsa
from fastapi.testclient import TestClient

from chatcube_relay import migrations, plans
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.store import Store

import plan_passes
from plan_passes import ISSUER, PLANS, account_of, day, make_pass, show, with_plan
from test_relay import Person, code_in, link_in, recovering, sent, token_of, with_recovery  # noqa: F401 (a fixture)

NUMBER = "+4915123456789"
OWN_PAGE = {"Origin": "http://testserver", "Sec-Fetch-Site": "same-origin"}
HOUR, DAY = 3600, 24 * 3600


def relay(tmp_path, **more):
    outbox = tmp_path / "outbox.jsonl"
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(outbox),
                        recovery_key=base64.b64encode(os.urandom(32)).decode(), **{**PLANS, **more})
    client = TestClient(create_app(settings))
    client.outbox = outbox
    return client


def all_texts(client) -> list[dict]:
    """Every SMS that went out."""
    time.sleep(0.2)                                 # a recovery's link is sent after the answer
    if not client.outbox.exists():
        return []
    return [e for e in map(json.loads, client.outbox.read_text().splitlines()) if e["channel"] == "phone"]


def texts(client, to: str) -> list[dict]:
    return [m for m in all_texts(client) if m["to"] == to]


def set_phone(client, person, number: str = NUMBER):
    return client.put("/v1/profile", headers=person.auth, json={"phone": number})


def resend(client, person):
    return client.post("/v1/profile/verify/resend", headers=person.auth, json={"channel": "phone"})


def phone_confirmed(client, person, number: str = NUMBER) -> None:
    r = set_phone(client, person, number)
    assert r.json()["sent"] == ["phone"], r.text
    code = code_in(sent(client, "phone", number)[-1])
    r = client.post("/v1/profile/verify", headers=person.auth, json={"channel": "phone", "code": code})
    assert r.json()["phone_verified"], r.text


# ---- no plan, no code ---------------------------------------------------------------

def test_without_a_paid_plan_no_code_is_sent(recovering):
    erin = Person(recovering, "Erin").join()
    r = set_phone(recovering, erin)
    # Saved, as a ChatCube from before 1.19 expects - and nothing texted.
    assert r.status_code == 200 and r.json()["phone"] == NUMBER and r.json()["sent"] == []
    assert r.json()["phone_codes_available"] and not r.json()["paid_plan"] and not r.json()["phone_verified"]
    assert not r.json()["phone_code_failed"]            # nothing failed: nothing was tried
    r = resend(recovering, erin)
    assert r.status_code == 402 and r.json()["error"] == "plan_required"
    assert all_texts(recovering) == []
    # The address beside it is confirmed as ever.
    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org", "phone": "+4915100000000"})
    assert r.json()["sent"] == ["email"]


def test_what_one_address_could_make_the_relay_send_before(recovering):
    # Forty new IDs, five codes each, one number: 200 SMS before 1.19.
    for i in range(40):
        bot = Person(recovering, f"bot{i}").join()
        set_phone(recovering, bot, "+88299000001")
        for _ in range(5):
            assert resend(recovering, bot).status_code == 402
    assert all_texts(recovering) == []


def test_a_relay_that_knows_no_portal_confirms_no_number(tmp_path):
    with relay(tmp_path, plan_issuer="", plan_keys="") as c:
        erin = Person(c, "Erin").join()
        r = set_phone(c, erin)
        assert not r.json()["phone_codes_available"] and r.json()["sent"] == []
        assert resend(c, erin).status_code == 503
        r = c.put("/v1/profile/plan", headers=erin.auth, json={"plan_pass": make_pass(erin.user_id)})
        assert r.status_code == 503 and r.json()["error"] == "not_configured"
        assert all_texts(c) == []


# ---- the pass -------------------------------------------------------------------------

def test_a_pass_gives_the_id_its_plan(recovering):
    erin = Person(recovering, "Erin").join()
    r = show(recovering, erin, paid_until="2099-01-31")
    assert r.status_code == 200 and r.json()["paid_plan"]
    assert time.gmtime(r.json()["paid_until"])[:5] == (2099, 1, 31, 23, 59)
    phone_confirmed(recovering, erin)
    # Nobody else is told: a plan is the owner's.
    frank = Person(recovering, "Frank").join()
    seen = recovering.get("/v1/users/" + erin.user_id, headers=frank.auth).json()
    assert "paid_plan" not in seen and "paid_until" not in seen


def test_only_the_portal_s_pass_for_this_id_is_taken(recovering):
    erin, mallory = Person(recovering, "Erin").join(), Person(recovering, "Mallory").join()
    other_key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    now = int(time.time())

    def refused(text: str, status: int = 403, code: str = "not_a_pass"):
        r = recovering.put("/v1/profile/plan", headers=erin.auth, json={"plan_pass": text})
        assert r.status_code == status and r.json()["error"] == code, r.text
        assert not recovering.get("/v1/profile", headers=erin.auth).json()["paid_plan"]

    refused(make_pass(erin.user_id, key=other_key))                         # signed by somebody else, under the key's name
    refused(make_pass(erin.user_id, key=other_key, kid="another"))          # a key the portal does not have
    refused(make_pass(erin.user_id, iss="https://evil.example.org"))
    refused(make_pass(erin.user_id, aud="another-service"))
    refused(make_pass(erin.user_id, purpose=None))                          # an identity token of the same key
    refused(make_pass(erin.user_id, iat=now - 7200, exp=now - 6600))        # ran out
    refused(make_pass(erin.user_id, exp=now + 30 * DAY))                    # good for too long to be the portal's
    refused(make_pass(erin.user_id, paid_until="soon"))
    refused(make_pass(erin.user_id, sub=""))
    refused("x" * 40)
    refused("a.b.c" + "x" * 20)
    good = make_pass(erin.user_id)
    refused(good[:-6] + ("AAAAAA" if not good.endswith("AAAAAA") else "BBBBBB"))
    refused(plan_passes.sign({"iss": ISSUER}, alg="none"))
    # Mallory's pass is Mallory's.
    refused(make_pass(mallory.user_id), 403, "other_id")
    # A plan that has ended is none.
    refused(make_pass(erin.user_id, paid_until=day(-2)), 402, "plan_required")
    assert all_texts(recovering) == []


def test_the_keys_are_read_as_a_key_set():
    assert list(plans.keys_of(plan_passes.JWKS)) == [plan_passes.KID]
    small = rsa.generate_private_key(public_exponent=65537, key_size=1024)
    assert plans.keys_of(plan_passes.jwks(small)) == {}                     # too short to sign for money
    assert plans.keys_of("not json") == {} and plans.keys_of({"keys": "none"}) == {}
    assert plans.keys_of({"keys": [{"kty": "EC", "kid": "k"}, {"kty": "RSA", "kid": "k"}]}) == {}
    assert plans.end_of_day("2027-01-31") == 1801439999 and plans.end_of_day("31.1.2027") is None
    assert plans.end_of_day(None) is None


def test_the_portal_s_keys_are_fetched_and_kept(monkeypatch):
    import io
    import urllib.request
    asked = []

    def portal(url, timeout):
        asked.append(url)
        return io.BytesIO(plan_passes.JWKS.encode())

    monkeypatch.setattr(urllib.request, "urlopen", portal)
    checker = plans.PlanChecker(Settings(plan_issuer=ISSUER + "/"))
    assert checker.configured
    assert checker.read(make_pass("u1")).user_id == "u1"
    assert checker.read(make_pass("u2")).account == account_of("u2")
    assert asked == [ISSUER + "/oauth/jwks"]                               # once
    # A key that is not among them is asked for once, not with every pass.
    other = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    for _ in range(3):
        with pytest.raises(plans.NotAPass):
            checker.read(make_pass("u1", key=other, kid="new"))
    assert len(asked) == 1
    # A portal that is away takes no plan back.
    monkeypatch.setattr(urllib.request, "urlopen", lambda url, timeout: (_ for _ in ()).throw(OSError("down")))
    later = time.time() + 2 * HOUR
    monkeypatch.setattr(time, "time", lambda: later)
    assert checker.read(make_pass("u1")).user_id == "u1"


def test_one_account_stands_for_one_id(recovering):
    erin = Person(recovering, "Erin").join()
    with_plan(recovering, erin, account="the-family-account")
    phone_confirmed(recovering, erin)
    # The same account for another ID: the plan moves, and the number of
    # the first goes with it.
    second = Person(recovering, "Erin's other").join()
    with_plan(recovering, second, account="the-family-account")
    mine = recovering.get("/v1/profile", headers=erin.auth).json()
    assert not mine["paid_plan"] and mine["phone"] == "" and not mine["phone_verified"]
    assert resend(recovering, erin).status_code == 404                      # no number there
    r = set_phone(recovering, erin, "+4915100000001")
    assert r.json()["sent"] == []
    # An ID's plan may come from another account later.
    with_plan(recovering, erin, account="erin-s-own-account")
    assert recovering.get("/v1/profile", headers=second.auth).json()["paid_plan"]


# ---- how many ---------------------------------------------------------------------------

def test_few_codes_go_to_one_number_whoever_asks(recovering):
    people = [with_plan(recovering, Person(recovering, f"P{i}").join()) for i in range(5)]
    answers = [set_phone(recovering, p) for p in people]
    assert [r.status_code for r in answers] == [200, 200, 200, 429, 429]
    assert answers[3].json()["error"] == "too_many_codes" and "this number" in answers[3].json()["error_description"]
    assert len(texts(recovering, NUMBER)) == 3
    # Another number is another matter.
    assert set_phone(recovering, people[3], "+4915100000002").json()["sent"] == ["phone"]


def test_few_codes_go_out_for_one_account_in_a_month(tmp_path, monkeypatch):
    with relay(tmp_path, phone_codes_per_month=4, sends_per_hour=100) as c:
        erin = with_plan(c, Person(c, "Erin").join())
        for i in range(4):
            assert set_phone(c, erin, f"+49151000001{i:02d}").json()["sent"] == ["phone"]
        r = set_phone(c, erin, "+4915100000199")
        assert r.status_code == 429 and "month" in r.json()["error_description"]
        # A new ID with the same account has no codes of its own.
        other = with_plan(c, Person(c, "Other").join(), account=account_of(erin.user_id))
        assert set_phone(c, other, "+4915100000200").status_code == 429
        assert len(all_texts(c)) == 4
        # Thirty days on there is one again.
        later = time.time() + 30 * DAY + 60
        monkeypatch.setattr(time, "time", lambda: later)
        other.login()                                   # a sign-in lasts thirty days
        with_plan(c, other, account=account_of(erin.user_id), paid_until=day(90))
        assert set_phone(c, other, "+4915100000201").json()["sent"] == ["phone"]


def test_all_sms_of_a_day_have_an_end_and_the_operator_is_told(tmp_path):
    with relay(tmp_path, sms_per_day=2, operator_email="ops@example.org") as c:
        people = [with_plan(c, Person(c, f"P{i}").join()) for i in range(4)]
        assert set_phone(c, people[0], "+4915100000301").json()["sent"] == ["phone"]
        assert set_phone(c, people[1], "+4915100000302").json()["sent"] == ["phone"]
        for person in people[2:]:
            r = set_phone(c, person, "+4915100000303")
            assert r.status_code == 503 and r.json()["error"] == "sms_paused"
        # No recovery link either - and the same answer for any number.
        r = c.post("/v1/recovery/start", json={"address": "+4915100000301"})
        assert r.status_code == 503 and r.json()["error"] == "sms_paused"
        assert len(all_texts(c)) == 2
        mails = sent(c, "email", "ops@example.org")
        assert len(mails) == 1 and "no more SMS" in mails[0]["subject"] and "2 SMS" in mails[0]["text"]


def test_a_relay_may_send_no_sms_at_all(tmp_path):
    with relay(tmp_path, sms_per_day=0) as c:
        erin = with_plan(c, Person(c, "Erin").join())
        assert set_phone(c, erin).status_code == 503 and all_texts(c) == []


# ---- recovery by the link texted to the phone ----------------------------------------------

def with_phone_recovery(client, person, number: str = NUMBER) -> None:
    with_plan(client, person)
    with_recovery(client, person)
    phone_confirmed(client, person, number)


def started(client, number: str = NUMBER) -> tuple[dict, str]:
    """A recovery asked for by the number: what the asking computer polls
    with, and the link texted."""
    before = len(texts(client, number))
    start = client.post("/v1/recovery/start", json={"address": number})
    assert start.status_code == 200, start.text
    assert start.json()["by_phone"] and start.json()["wait"] == DAY
    sms = sent(client, "phone", number, before + 1)[-1]
    return {"recovery_id": start.json()["recovery_id"], "poll_token": start.json()["poll_token"]}, link_in(sms)


def test_the_id_comes_back_by_the_link_texted_to_its_number(recovering, monkeypatch):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    # The number written as people write it.
    start = recovering.post("/v1/recovery/start", json={"address": " +49 (151) 2345-6789 "})
    assert start.status_code == 200 and start.json()["by_phone"]
    ask = {"recovery_id": start.json()["recovery_id"], "poll_token": start.json()["poll_token"]}
    sms = sent(recovering, "phone", NUMBER, 2)[-1]
    assert len(sms["text"]) <= 160 and sms["text"].isascii()               # one SMS, whatever the gateway
    link = link_in(sms)
    assert recovering.post("/v1/recovery/poll", json=ask).json()["status"] == "pending"
    # Opening the link only asks, and says that it takes a day.
    page = recovering.get(link)
    assert page.status_code == 200 and 'method="post"' in page.text and "24 hours" in page.text
    assert recovering.post("/recover", data={"token": token_of(link)},
                           headers={"Origin": "https://evil.example.org"}).status_code == 403
    with recovering.websocket_connect("/v1/ws", headers=erin.auth) as device:
        assert device.receive_json()["type"] == "hello"
        done = recovering.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE)
        assert done.status_code == 200 and "handed over in 24 hours" in done.text
        # Every device signed in to the ID is told at once...
        told = device.receive_json()
        assert told["type"] == "recovery.waiting" and told["release_at"] > time.time() + DAY - 60
    # ...and whenever it looks; so is the address.
    waiting = recovering.get("/v1/profile", headers=erin.auth).json()["recovery_waiting"]
    assert waiting and waiting["release_at"] == told["release_at"]
    mail = sent(recovering, "email", "erin@example.org", 2)[-1]
    assert "phone number" in mail["subject"] and "/stop-recovery?token=" in mail["text"]
    # Not yet: the computer that asked waits.
    r = recovering.post("/v1/recovery/poll", json=ask)
    assert r.status_code == 202 and r.json()["status"] == "waiting" and DAY - 60 < r.json()["release_in"] <= DAY + 1
    assert "secret_key" not in r.text
    assert recovering.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE).status_code == 410
    almost = time.time() + DAY - 120
    monkeypatch.setattr(time, "time", lambda: almost)
    assert recovering.post("/v1/recovery/poll", json=ask).json()["status"] == "waiting"
    # A day later it is handed over, once.
    later = almost + 180
    monkeypatch.setattr(time, "time", lambda: later)
    r = recovering.post("/v1/recovery/poll", json=ask)
    assert r.status_code == 200 and r.json()["user_id"] == erin.user_id and r.json()["main_token"], r.text
    assert base64.b64decode(r.json()["secret_key"])[32:] == erin.public
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 410
    notice = sent(recovering, "email", "erin@example.org", 3)[-1]
    assert "was recovered" in notice["subject"] and "texted" in notice["text"]


def test_a_device_of_the_id_stops_it(recovering):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    ask, link = started(recovering)
    assert recovering.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE).status_code == 200
    assert recovering.get("/v1/profile", headers=erin.auth).json()["recovery_waiting"]
    # Nobody but the owner: another ID's device stops nothing of Erin's.
    mallory = Person(recovering, "Mallory").join()
    assert recovering.delete("/v1/recovery/waiting", headers=mallory.auth).status_code == 200
    assert recovering.post("/v1/recovery/poll", json=ask).json()["status"] == "waiting"
    assert recovering.delete("/v1/recovery/waiting").status_code == 401
    r = recovering.delete("/v1/recovery/waiting", headers=erin.auth)
    assert r.status_code == 200 and r.json()["recovery_waiting"] is None
    r = recovering.post("/v1/recovery/poll", json=ask)
    assert r.status_code == 410 and r.json()["error"] == "stopped"
    # The link e-mailed to stop it has nothing left to stop.
    mail = sent(recovering, "email", "erin@example.org", 2)[-1]
    assert "/stop-recovery" in mail["text"] and recovering.get(link_in(mail)).status_code == 410


def test_a_recovery_is_stopped_before_its_link_is_confirmed_too(recovering):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    ask, link = started(recovering)
    recovering.delete("/v1/recovery/waiting", headers=erin.auth)
    assert recovering.get(link).status_code == 410
    assert recovering.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE).status_code == 410
    assert recovering.post("/v1/recovery/poll", json=ask).json()["error"] == "stopped"


def test_the_link_e_mailed_to_the_address_stops_it(recovering, monkeypatch):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    ask, link = started(recovering)
    recovering.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE)
    stop = link_in(sent(recovering, "email", "erin@example.org", 2)[-1])
    # Opening it only asks; the button is the relay's own page's.
    page = recovering.get(stop)
    assert page.status_code == 200 and 'action="stop-recovery"' in page.text
    assert recovering.post("/v1/recovery/poll", json=ask).json()["status"] == "waiting"
    assert recovering.post("/stop-recovery", data={"token": token_of(stop)},
                           headers={"Origin": "https://evil.example.org"}).status_code == 403
    with recovering.websocket_connect("/v1/ws", headers=erin.auth) as device:
        assert device.receive_json()["type"] == "hello"
        done = recovering.post("/stop-recovery", data={"token": token_of(stop)}, headers=OWN_PAGE)
        assert done.status_code == 200 and "Stopped" in done.text
        assert device.receive_json()["type"] == "recovery.stopped"
    assert recovering.post("/v1/recovery/poll", json=ask).json()["error"] == "stopped"
    assert recovering.post("/stop-recovery", data={"token": token_of(stop)}, headers=OWN_PAGE).status_code == 410
    # Not handed over a day later either.
    later = time.time() + DAY + 60
    monkeypatch.setattr(time, "time", lambda: later)
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 410


def test_a_recovery_by_phone_does_not_tell_whether_a_number_is_known(recovering):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    frank = with_plan(recovering, Person(recovering, "Frank").join())
    phone_confirmed(recovering, frank, "+4915100000401")                   # confirmed, and recovery off
    answers = [recovering.post("/v1/recovery/start", json={"address": number})
               for number in (NUMBER, "+4915100000401", "+4915100000402")]
    assert [r.status_code for r in answers] == [200, 200, 200]
    assert [sorted(r.json()) for r in answers] == [sorted(answers[0].json())] * 3
    for r in answers:
        ask = {"recovery_id": r.json()["recovery_id"], "poll_token": r.json()["poll_token"]}
        assert recovering.post("/v1/recovery/poll", json=ask).status_code == 202
    # One link went out: to the number of the ID with recovery on.
    assert [m["to"] for m in all_texts(recovering) if "recover" in m["text"]] == [NUMBER]
    assert recovering.post("/v1/recovery/start", json={"address": "0151 2345"}).status_code == 400


def test_few_recovery_links_are_texted_to_one_number(recovering, monkeypatch):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    links = lambda: [m for m in texts(recovering, NUMBER) if "recover" in m["text"]]
    start = lambda number=NUMBER: recovering.post("/v1/recovery/start", json={"address": number})
    assert [start().status_code for _ in range(3)] == [200, 200, 429]
    assert len(links()) == 2
    # The same for a number nobody has: how many were asked for is counted, not who has it.
    assert [start("+4915100000501").status_code for _ in range(3)] == [200, 200, 429]
    # Two a day, five in thirty days.
    now = time.time()
    for days in (1, 2):
        monkeypatch.setattr(time, "time", lambda: now + days * (DAY + 60))
        start(), start()
    monkeypatch.setattr(time, "time", lambda: now + 4 * DAY)
    assert start().status_code == 429
    assert len(links()) == 5
    monkeypatch.setattr(time, "time", lambda: now + 31 * DAY)
    assert start().status_code == 200


def test_a_plan_that_ends_takes_nothing_away(recovering, monkeypatch):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    later = time.time() + 40 * DAY
    monkeypatch.setattr(time, "time", lambda: later)
    erin.login()                                        # a sign-in lasts thirty days
    mine = recovering.get("/v1/profile", headers=erin.auth).json()
    assert not mine["paid_plan"] and mine["phone_verified"] and mine["phone"] == NUMBER
    # The number still brings the ID back...
    ask, link = started(recovering)
    assert recovering.get(link).status_code == 200
    # ...but another number is not confirmed without a plan.
    assert set_phone(recovering, erin, "+4915100000601").json()["sent"] == []
    assert resend(recovering, erin).status_code == 402


def test_the_texted_link_is_dead_once_the_number_was_changed(recovering):
    erin = Person(recovering, "Erin").join()
    with_phone_recovery(recovering, erin)
    started = recovering.post("/v1/recovery/start", json={"address": NUMBER}).json()
    token = token_of(link_in(texts(recovering, NUMBER)[-1]))
    assert recovering.get("/recover", params={"token": token}).status_code == 200
    # Its owner took the number out: it is not theirs any more, and whoever
    # reads its SMS confirms nothing.
    assert not set_phone(recovering, erin, "").json()["phone_verified"]
    for answer in (recovering.get("/recover", params={"token": token}),
                   recovering.post("/recover", data={"token": token}, headers=OWN_PAGE)):
        assert answer.status_code == 410 and "does not work any more" in answer.text
    poll = recovering.post("/v1/recovery/poll", json={k: started[k] for k in ("recovery_id", "poll_token")})
    assert poll.status_code == 202 and poll.json()["status"] == "pending"
    assert recovering.get("/v1/profile", headers=erin.auth).json()["recovery_waiting"] is None


def test_an_address_changed_and_not_confirmed_leaves_the_number_its_way(tmp_path):
    """1.20: what the texted link brings back is the ID, not the address -
    the ID waits for that one's own link, before and after."""
    with relay(tmp_path, phone_recovery_wait_seconds=0) as client:
        erin = Person(client, "Erin").join()
        with_phone_recovery(client, erin)
        r = client.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.net"})
        assert r.json()["waits_for_email"] and not r.json()["email_verified"]
        started = client.post("/v1/recovery/start", json={"address": NUMBER}).json()
        token = token_of(link_in(texts(client, NUMBER)[-1]))
        assert client.post("/recover", data={"token": token}, headers=OWN_PAGE).status_code == 200
        poll = client.post("/v1/recovery/poll", json={k: started[k] for k in ("recovery_id", "poll_token")})
        assert poll.status_code == 200 and poll.json()["user_id"] == erin.user_id, poll.text
        profile = client.get("/v1/profile", headers=erin.auth).json()
        assert profile["waits_for_email"] and not profile["email_verified"] and profile["phone_verified"]


def test_a_relay_without_a_wait_hands_over_at_once(tmp_path):
    with relay(tmp_path, phone_recovery_wait_seconds=0) as c:
        erin = Person(c, "Erin").join()
        with_phone_recovery(c, erin)
        start = c.post("/v1/recovery/start", json={"address": NUMBER}).json()
        link = link_in(sent(c, "phone", NUMBER, 2)[-1])
        assert "24 hours" not in c.get(link).text
        assert "on its way" in c.post("/recover", data={"token": token_of(link)}, headers=OWN_PAGE).text
        r = c.post("/v1/recovery/poll", json={"recovery_id": start["recovery_id"], "poll_token": start["poll_token"]})
        assert r.status_code == 200 and r.json()["secret_key"]


def test_recovery_by_phone_needs_a_relay_that_texts(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), **PLANS)
    with TestClient(create_app(settings)) as c:
        r = c.post("/v1/recovery/start", json={"address": NUMBER})
        assert r.status_code == 503 and r.json()["error"] == "not_configured"


# ---- the database -----------------------------------------------------------------------------

@pytest.mark.on_file
def test_a_relay_1_18_database_is_brought_along(tmp_path):
    path = tmp_path / "r118.sqlite3"
    db = sqlite3.connect(path, isolation_level=None)
    for migration in migrations.MIGRATIONS[:17]:
        migration.apply(db)
    db.execute("INSERT INTO users(user_id, public_key, display_name, created_at) VALUES ('u1', x'00', 'Erin', 1)")
    db.execute("INSERT INTO recovery(user_id, email, phone, email_verified, phone_verified, updated_at) "
               "VALUES ('u1', 'erin@example.org', '+4915123456789', 1, 1, 1)")
    db.execute("INSERT INTO recoveries(recovery_id, user_id, poll_digest, expires_at) VALUES ('r1', 'u1', 'd', ?)",
               (int(time.time()) + 600,))
    db.execute("PRAGMA user_version = 17")
    db.close()
    store = Store(str(path))
    assert store.migrations_applied == [18]
    # A recovery under way was by e-mail, and nobody has a plan yet; a
    # number that was confirmed stays so.
    recovery = store.get_recovery("r1")
    assert recovery["channel"] == "email" and recovery["release_at"] is None and recovery["cancelled_at"] is None
    assert store.get_plan("u1") is None and store.get_contacts("u1").phone_verified
    store.put_plan("u1", "account-1", 2_000_000_000)
    assert store.plan_holder("account-1") == "u1" and store.get_plan("u1")["paid_until"] == 2_000_000_000
    store.close()
