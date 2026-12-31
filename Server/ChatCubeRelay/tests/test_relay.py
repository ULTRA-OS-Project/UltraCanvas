"""The relay end to end, through FastAPI's test client."""

from __future__ import annotations

import base64
import time

import pytest
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat
from fastapi.testclient import TestClient

from chatcube_relay import devices, roster
from chatcube_relay.app import create_app
import chatcube_relay.app as relay_app
from chatcube_relay.config import Settings
from chatcube_relay.identity import login_message, prekey_message, register_message, user_id_for
from chatcube_relay.notify import Notifier
from chatcube_relay.store import Store
from plan_passes import PLANS, with_plan


# The main device of everyone who joined: where a test's copy for them goes
# unless it says otherwise.
MAIN: dict[str, str] = {}


def main_of(user_id: str) -> str:
    return MAIN.get(user_id, "0" * 16)


class Person:
    """An ID, and the one device it is used on: the main one."""

    def __init__(self, client: TestClient, name: str) -> None:
        self.client = client
        self.name = name
        self.key = Ed25519PrivateKey.generate()
        self.public = self.key.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)
        self.public_b64 = base64.b64encode(self.public).decode()
        self.user_id = user_id_for(self.public)
        self.device_key = Ed25519PrivateKey.generate()
        self.device_public = self.device_key.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)
        self.device_b64 = base64.b64encode(self.device_public).decode()
        self.device_id = devices.device_id_for(self.device_public)
        self.devices = devices.State()          # the ID's device list, as this device follows it
        self.token = ""

    def sign(self, data: bytes) -> str:
        """With the ID's key."""
        return base64.b64encode(self.key.sign(data)).decode()

    def sign_as_device(self, data: bytes) -> str:
        return base64.b64encode(self.device_key.sign(data)).decode()

    def register(self):
        return self.client.post("/v1/register", json={
            "public_key": self.public_b64, "display_name": self.name,
            "signature": self.sign(register_message(self.public_b64, self.name))})

    def device_entry(self, action: str, device: str, key_b64: str = "", note: str = "", sign=None) -> dict:
        """An entry after the list as it stands, signed by the ID - or by `sign`."""
        named = action in ("main", "add")
        e = {"seq": self.devices.seq + 1, "prev": self.devices.head, "action": action, "device": device,
             "key": key_b64 if named else "", "at": 1_700_000_000_000, "note": note,
             "cert": self.sign(devices.cert_message(self.user_id, key_b64)) if named else ""}
        return {**e, "sig": (sign or self.sign)(devices.statement(self.user_id, e))}

    def begin(self):
        """The ID's list begun with this device as its main one: taken with
        nobody signed in, because nobody could be."""
        entry = self.device_entry("main", self.device_id, self.device_b64)
        r = self.client.post("/v1/devices", json={"user_id": self.user_id, "entry": entry})
        if r.status_code == 200:
            self.devices = devices.apply(self.user_id, self.public, devices.clean(entry), self.devices)
            MAIN[self.user_id] = self.device_id
        return r

    def login(self, **more) -> None:
        nonce = self.client.post("/v1/login/challenge", json={"user_id": self.user_id}).json()["nonce"]
        r = self.client.post("/v1/login", json={
            "user_id": self.user_id, "device": self.device_id, "nonce": nonce,
            "signature": self.sign_as_device(login_message(nonce, self.device_id)), **more})
        assert r.status_code == 200, r.text
        assert r.json()["requests"] is True         # how a client knows what the relay can do
        assert r.json()["device"] == self.device_id
        self.token = r.json()["token"]

    @property
    def auth(self) -> dict[str, str]:
        return {"Authorization": "Bearer " + self.token}

    def join(self, **more) -> "Person":
        assert self.register().status_code == 200
        assert self.begin().status_code == 200
        self.login(**more)
        return self

    def elsewhere(self) -> "Person":
        """The same ID on another computer: its key, and a device key of that
        computer's own - what a recovery, or a copied key, leaves there."""
        other = Person(self.client, self.name)
        other.key, other.public, other.public_b64, other.user_id = self.key, self.public, self.public_b64, self.user_id
        other.devices = self.devices
        return other

    def try_login(self):
        nonce = self.client.post("/v1/login/challenge", json={"user_id": self.user_id}).json()["nonce"]
        return self.client.post("/v1/login", json={
            "user_id": self.user_id, "device": self.device_id, "nonce": nonce,
            "signature": self.sign_as_device(login_message(nonce, self.device_id))})

    def add(self, other: "Person"):
        return self.client.put("/v1/contacts/" + other.user_id, headers=self.auth)

    def write(self, other: "Person", *ids: str):
        return self.client.post("/v1/messages", headers=self.auth, json={"messages": [
            {"to": other.user_id, "device": main_of(other.user_id), "message_id": i, "conversation": self.user_id, "envelope": "E"} for i in ids]})

    def entry(self, group_id: str, state: roster.State, action: str, subject: str = "", note: str = "") -> dict:
        """An entry this person signs into a group's log."""
        e = {"seq": state.seq + 1, "prev": state.head, "action": action, "actor": self.user_id,
             "subject": subject or self.user_id, "at": 1_700_000_000_000, "note": note, "key": self.public_b64}
        return {**e, "sig": self.sign(roster.statement(group_id, e))}


@pytest.fixture
def client(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"),
                        stun_urls=["stun:stun.example.org:3478"],
                        turn_urls=["turn:turn.example.org:3478"], turn_secret="s3cret",
                        telegram_api_id=1017053, telegram_api_hash="0123456789abcdef0123456789abcdef")
    with TestClient(create_app(settings)) as c:
        yield c


def test_register_derives_the_user_id_and_needs_the_key(client):
    alice = Person(client, "Alice")
    r = alice.register()
    assert r.status_code == 200 and r.json()["user_id"] == alice.user_id
    assert alice.register().status_code == 200          # idempotent for the same key

    mallory = Person(client, "Mallory")
    bad = client.post("/v1/register", json={
        "public_key": alice.public_b64, "display_name": "Alice",
        "signature": mallory.sign(register_message(alice.public_b64, "Alice"))})
    assert bad.status_code == 400 and bad.json()["error"] == "invalid_signature"


def test_login_is_challenge_response_and_single_use(client):
    alice = Person(client, "Alice")
    alice.register()
    assert alice.begin().status_code == 200
    nonce = client.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
    other = Person(client, "Other")
    wrong = client.post("/v1/login", json={"user_id": alice.user_id, "device": alice.device_id, "nonce": nonce,
                                           "signature": other.sign_as_device(login_message(nonce, alice.device_id))})
    assert wrong.status_code == 401
    # The nonce was spent by the failed attempt.
    replay = client.post("/v1/login", json={"user_id": alice.user_id, "device": alice.device_id, "nonce": nonce,
                                            "signature": alice.sign_as_device(login_message(nonce, alice.device_id))})
    assert replay.status_code == 401
    alice.login()
    assert client.get("/v1/contacts", headers=alice.auth).status_code == 200
    assert client.get("/v1/contacts").status_code == 401
    assert client.post("/v1/logout", headers=alice.auth).status_code == 200
    assert client.get("/v1/contacts", headers=alice.auth).status_code == 401


def test_a_device_signs_in_not_the_id(client):
    """Signing in is a device's, with its own key (relay 1.11): the ID's key
    signs the list of its devices, and opens no session."""
    alice = Person(client, "Alice")
    alice.register()

    def attempt(signature_of, **fields):
        nonce = client.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
        return client.post("/v1/login", json={"user_id": alice.user_id, "nonce": nonce,
                                              "signature": signature_of(nonce), **fields})

    def as_device(nonce):
        return alice.sign_as_device(login_message(nonce, alice.device_id))

    # An ID with no list yet has no device that could sign in.
    r = attempt(as_device, device=alice.device_id)
    assert r.status_code == 403 and r.json()["error"] == "unknown_device"
    assert alice.begin().status_code == 200
    # A ChatCube from before devices names none: it is told to update.
    r = attempt(lambda nonce: alice.sign(b"chatcube-login-v1\n" + nonce.encode()))
    assert r.status_code == 426 and r.json()["error"] == "upgrade_required"
    # The ID's key, though it is the ID's own: not for the device's name either.
    r = attempt(lambda nonce: alice.sign(login_message(nonce, alice.device_id)), device=alice.device_id)
    assert r.status_code == 401 and r.json()["error"] == "invalid_signature"
    # A device that is not on the list - its key is nobody's here.
    stranger = Person(client, "Stranger")
    r = attempt(lambda nonce: stranger.sign_as_device(login_message(nonce, stranger.device_id)),
                device=stranger.device_id)
    assert r.status_code == 403 and r.json()["error"] == "unknown_device"
    # What is signed names the device: a signature for another name is none.
    r = attempt(lambda nonce: alice.sign_as_device(login_message(nonce, stranger.device_id)), device=alice.device_id)
    assert r.status_code == 401
    r = attempt(as_device, device=alice.device_id)
    assert r.status_code == 200 and r.json()["device"] == alice.device_id and r.json()["devices"] is True


def test_contacts_and_presence(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    r = client.put("/v1/contacts/" + bob.user_id, headers=alice.auth)
    assert r.status_code == 200 and r.json()["display_name"] == "Bob"
    assert r.json()["presence"] == "offline"
    assert client.put("/v1/contacts/" + alice.user_id, headers=alice.auth).status_code == 400
    assert client.put("/v1/contacts/" + "0" * 32, headers=alice.auth).status_code == 404

    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        assert a.receive_json()["type"] == "hello"
        with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
            assert b.receive_json()["type"] == "hello"
            presence = a.receive_json()
            assert presence == {"type": "presence", "from": bob.user_id, "status": "online"}
            contacts = client.get("/v1/contacts", headers=alice.auth).json()["contacts"]
            assert contacts[0]["presence"] == "online"
        gone = a.receive_json()
        assert abs(gone.pop("last_seen") - time.time()) < 5
        assert gone == {"type": "presence", "from": bob.user_id, "status": "offline"}


def contact_of(client, owner: Person, person: Person) -> dict:
    contacts = client.get("/v1/contacts", headers=owner.auth).json()["contacts"]
    return next(c for c in contacts if c["user_id"] == person.user_id)


def test_last_seen_is_when_the_last_device_went(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    # Never online: nothing to say, rather than a made-up time.
    added = client.put("/v1/contacts/" + bob.user_id, headers=alice.auth).json()
    assert added["presence"] == "offline" and "last_seen" not in added
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        assert a.receive_json()["type"] == "hello"
        with client.websocket_connect("/v1/ws", headers=bob.auth) as desk:
            assert desk.receive_json()["type"] == "hello"
            # Online: the time would only be the last connection's, so it is left out.
            assert a.receive_json() == {"type": "presence", "from": bob.user_id, "status": "online"}
            assert "last_seen" not in contact_of(client, alice, bob)
            with client.websocket_connect("/v1/ws", headers=bob.auth) as phone:
                assert phone.receive_json()["type"] == "hello"
            # One device of two gone: still online, nobody is told anything.
            a.send_json({"type": "ping"})
            assert a.receive_json() == {"type": "pong"}
        gone = a.receive_json()
        assert gone["status"] == "offline" and gone["last_seen"] == contact_of(client, alice, bob)["last_seen"]
    # Looked up by id alone, the time is not told.
    assert "last_seen" not in client.get("/v1/users/" + bob.user_id, headers=alice.auth).json()


def test_last_seen_not_shared_is_neither_told_nor_kept(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    client.put("/v1/contacts/" + bob.user_id, headers=alice.auth)
    assert client.get("/v1/profile", headers=bob.auth).json()["share_last_seen"] is True
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        assert b.receive_json()["type"] == "hello"
    assert contact_of(client, alice, bob)["last_seen"]
    store = client.app.state.store

    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        assert a.receive_json()["type"] == "hello"
        r = client.put("/v1/profile", json={"share_last_seen": False}, headers=bob.auth)
        assert r.status_code == 200 and r.json()["share_last_seen"] is False
        assert r.json()["display_name"] == "Bob"            # the rest stays
        # Whoever is online drops the time they had, now.
        assert a.receive_json() == {"type": "presence", "from": bob.user_id, "status": "offline"}
        assert "last_seen" not in contact_of(client, alice, bob)
        assert store.get_user(bob.user_id).last_seen == 0
        # Online and gone again: nothing kept, nothing told - only the presence.
        with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
            assert b.receive_json()["type"] == "hello"
            assert a.receive_json()["status"] == "online"
        assert a.receive_json() == {"type": "presence", "from": bob.user_id, "status": "offline"}
        assert store.get_user(bob.user_id).last_seen == 0
        # Said again, nothing changed: nobody is told.
        client.put("/v1/profile", json={"share_last_seen": False}, headers=bob.auth)
        a.send_json({"type": "ping"})
        assert a.receive_json() == {"type": "pong"}
    # The switch is about one's own time: Bob still sees Alice's.
    assert contact_of(client, bob, alice)["last_seen"]

    # On again: from the next time on, not the time from before.
    assert client.put("/v1/profile", json={"share_last_seen": True},
                      headers=bob.auth).json()["share_last_seen"] is True
    assert "last_seen" not in contact_of(client, alice, bob)
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        assert b.receive_json()["type"] == "hello"
    assert contact_of(client, alice, bob)["last_seen"]


def test_last_seen_shared_again_while_online(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    client.put("/v1/contacts/" + bob.user_id, headers=alice.auth)
    client.put("/v1/profile", json={"share_last_seen": False}, headers=bob.auth)
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        assert b.receive_json()["type"] == "hello"
        client.put("/v1/profile", json={"share_last_seen": True}, headers=bob.auth)
        assert "last_seen" not in contact_of(client, alice, bob)      # online
    assert contact_of(client, alice, bob)["last_seen"]


def test_the_person_added_is_told_and_keeps_the_contact(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    carol = Person(client, "Carol").join()
    # Bob online: told now, with Alice's key to check her id by.
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        assert b.receive_json()["type"] == "hello"
        assert client.put("/v1/contacts/" + bob.user_id, headers=alice.auth).status_code == 200
        frame = b.receive_json()
        assert frame["type"] == "contact.added"
        assert frame["contact"]["user_id"] == alice.user_id
        assert frame["contact"]["public_key"] == alice.public_b64
        assert frame["contact"]["display_name"] == "Alice"
        # Added again: nothing new to tell.
        assert client.put("/v1/contacts/" + bob.user_id, headers=alice.auth).status_code == 200
        b.send_json({"type": "ping"})
        assert b.receive_json() == {"type": "pong"}
    # Carol away: Alice is in her list at her next sign-in.
    assert client.put("/v1/contacts/" + carol.user_id, headers=alice.auth).status_code == 200
    contacts = client.get("/v1/contacts", headers=carol.auth).json()["contacts"]
    assert [c["user_id"] for c in contacts] == [alice.user_id]
    # Carol had removed Alice; Alice adding her again is no news.
    assert client.delete("/v1/contacts/" + alice.user_id, headers=carol.auth).status_code == 200
    assert client.put("/v1/contacts/" + carol.user_id, headers=alice.auth).status_code == 200
    assert client.get("/v1/contacts", headers=carol.auth).json()["contacts"] == []


def test_recovery_email_and_phone_are_the_owners_alone(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    r = client.put("/v1/profile", headers=alice.auth,
                   json={"email": "alice@example.org", "phone": "+49 151 2345 6789"})
    assert r.status_code == 200, r.text
    assert r.json()["email"] == "alice@example.org" and r.json()["phone"] == "+49 151 2345 6789"
    assert r.json()["display_name"] == "Alice"          # left out: unchanged
    mine = client.get("/v1/profile", headers=alice.auth).json()
    assert mine["email"] == "alice@example.org" and mine["user_id"] == alice.user_id
    # Nobody else is told: not by id, not as a contact.
    seen = client.get("/v1/users/" + alice.user_id, headers=bob.auth).json()
    assert "email" not in seen and "phone" not in seen
    client.put("/v1/contacts/" + alice.user_id, headers=bob.auth)
    contact = client.get("/v1/contacts", headers=bob.auth).json()["contacts"][0]
    assert "email" not in contact and "phone" not in contact
    # A name alone leaves them; "" removes one.
    r = client.put("/v1/profile", headers=alice.auth, json={"display_name": "Alice B."})
    assert r.json()["email"] == "alice@example.org" and r.json()["display_name"] == "Alice B."
    r = client.put("/v1/profile", headers=alice.auth, json={"phone": ""})
    assert r.json()["phone"] == "" and r.json()["email"] == "alice@example.org"
    # What is plainly not one is refused.
    assert client.put("/v1/profile", headers=alice.auth, json={"email": "alice"}).status_code == 422
    assert client.put("/v1/profile", headers=alice.auth, json={"phone": "0151 2345"}).status_code == 422
    assert client.put("/v1/profile", headers=alice.auth, json={"phone": "+1 2"}).status_code == 422
    assert client.get("/v1/profile").status_code == 401


def test_offline_queue_is_store_and_forward(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    copy = {"to": bob.user_id, "device": main_of(bob.user_id), "message_id": "m-1", "conversation": alice.user_id, "envelope": "CIPHERTEXT"}
    r = client.post("/v1/messages", headers=alice.auth, json={"messages": [copy]})
    assert r.status_code == 200
    first_id = r.json()["accepted"][0]["id"]
    # A resend after a lost answer is not queued twice.
    again = client.post("/v1/messages", headers=alice.auth, json={"messages": [copy]})
    assert again.json()["accepted"][0]["id"] is None

    pending = client.get("/v1/messages", headers=bob.auth).json()["messages"]
    assert len(pending) == 1
    assert pending[0]["from"] == alice.user_id and pending[0]["envelope"] == "CIPHERTEXT"
    assert client.get("/v1/messages", headers=alice.auth).json()["messages"] == []
    assert client.post("/v1/messages/ack", headers=bob.auth, json={"ids": [first_id]}).json()["deleted"] == 1
    assert client.get("/v1/messages", headers=bob.auth).json()["messages"] == []

    big = dict(copy, message_id="m-2", envelope="x" * (64 * 1024 + 1))
    assert client.post("/v1/messages", headers=alice.auth, json={"messages": [big]}).status_code == 413


def test_a_message_to_an_online_device_is_pushed(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        b.receive_json()
        client.post("/v1/messages", headers=alice.auth, json={"messages": [
            {"to": bob.user_id, "device": main_of(bob.user_id), "message_id": "m-9", "conversation": alice.user_id, "envelope": "E"}]})
        frame = b.receive_json()
        assert frame["type"] == "message.new"
        assert frame["message"]["message_id"] == "m-9" and frame["message"]["from"] == alice.user_id


def test_groups_fan_out_only_between_members(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    carol = Person(client, "Carol").join()
    eve = Person(client, "Eve").join()
    g = client.post("/v1/groups", headers=alice.auth,
                    json={"title": "Team", "members": [bob.user_id, carol.user_id]}).json()
    assert g["owner"] == alice.user_id and set(g["members"]) == {alice.user_id, bob.user_id, carol.user_id}
    conversation = g["conversation"]
    assert conversation == "group:" + g["group_id"]

    copies = [{"to": m, "device": main_of(m), "message_id": "g-1", "conversation": conversation, "envelope": "E-" + m}
              for m in (bob.user_id, carol.user_id)]
    assert client.post("/v1/messages", headers=alice.auth, json={"messages": copies}).status_code == 200
    assert client.get("/v1/messages", headers=carol.auth).json()["messages"][0]["envelope"] == "E-" + carol.user_id

    # Not a member: neither sending into the group nor being sent to.
    assert client.post("/v1/messages", headers=eve.auth, json={"messages": [
        {"to": bob.user_id, "device": main_of(bob.user_id), "message_id": "x", "conversation": conversation, "envelope": "E"}]}).status_code == 403
    assert client.post("/v1/messages", headers=alice.auth, json={"messages": [
        {"to": eve.user_id, "device": main_of(eve.user_id), "message_id": "y", "conversation": conversation, "envelope": "E"}]}).status_code == 403
    assert client.get("/v1/groups/" + g["group_id"], headers=eve.auth).status_code == 404

    # Only the owner removes someone else; anyone may leave.
    assert client.delete("/v1/groups/%s/members/%s" % (g["group_id"], carol.user_id),
                         headers=bob.auth).status_code == 403
    assert client.delete("/v1/groups/%s/members/%s" % (g["group_id"], bob.user_id),
                         headers=bob.auth).status_code == 200
    assert bob.user_id not in client.get("/v1/groups/" + g["group_id"], headers=alice.auth).json()["members"]
    assert [x["group_id"] for x in client.get("/v1/groups", headers=carol.auth).json()["groups"]] == [g["group_id"]]


def test_group_renamed_by_a_member_and_told_to_everyone(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    eve = Person(client, "Eve").join()
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [bob.user_id]}).json()
    path = "/v1/groups/" + g["group_id"]
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        a.receive_json()
        renamed = client.patch(path, headers=bob.auth, json={"title": "Crew"})
        assert renamed.status_code == 200 and renamed.json()["title"] == "Crew"
        frame = a.receive_json()
        assert frame["type"] == "group.update" and frame["group"]["title"] == "Crew"
    assert client.get(path, headers=alice.auth).json()["title"] == "Crew"
    # Not a member, or no name: refused.
    assert client.patch(path, headers=eve.auth, json={"title": "Mine"}).status_code == 404
    assert client.patch(path, headers=alice.auth, json={"title": ""}).status_code == 422


def test_every_change_to_a_group_raises_its_revision(client):
    # A client keeps the highest revision it saw and drops an older record:
    # its requests' replies and the pushes arrive on two connections.
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    eve = Person(client, "Eve").join()
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [bob.user_id]}).json()
    assert g["revision"] == 1
    path = "/v1/groups/" + g["group_id"]
    seen = [1]

    def changed(response):
        assert response.status_code == 200
        revision = client.get(path, headers=alice.auth).json()["revision"]
        assert revision == seen[-1] + 1
        seen.append(revision)
        return response

    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        b.receive_json()
        renamed = changed(client.patch(path, headers=alice.auth, json={"title": "Crew"})).json()
        frame = b.receive_json()
        # The push and the reply carry the same revision for the same state.
        assert frame["group"]["title"] == "Crew" and frame["group"]["revision"] == renamed["revision"] == 2
    changed(client.patch(path, headers=bob.auth, json={"description": "Ours"}))
    changed(client.post(path + "/members", headers=alice.auth, json={"user_id": eve.user_id}))
    # Adding someone already in changes nothing, and the revision stays.
    before = client.get(path, headers=alice.auth).json()["revision"]
    assert client.post(path + "/members", headers=alice.auth, json={"user_id": eve.user_id}).status_code == 200
    assert client.get(path, headers=alice.auth).json()["revision"] == before
    changed(client.put(path + "/public", headers=alice.auth, json={"public": True}))
    # The member taken out is told at the revision the removal made, so an
    # older record of the group arriving after it cannot put the group back.
    with client.websocket_connect("/v1/ws", headers=eve.auth) as e:
        e.receive_json()
        changed(client.delete(path + "/members/" + eve.user_id, headers=alice.auth))
        frame = e.receive_json()
        assert frame["group"]["removed"] is True and frame["group"]["revision"] == seen[-1]
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        b.receive_json()
        changed(client.put(path + "/blocked/" + bob.user_id, headers=alice.auth))
        frame = b.receive_json()
        assert frame["group"]["removed"] is True and frame["group"]["revision"] == seen[-1]
    assert [g["revision"] for g in client.get("/v1/groups", headers=alice.auth).json()["groups"]] == [seen[-1]]


def test_a_public_group_is_listed_and_joined_by_anyone(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    eve = Person(client, "Eve").join()
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "ULTRA OS lounge", "members": []}).json()
    other = client.post("/v1/groups", headers=alice.auth, json={"title": "Private team", "members": []}).json()
    path = "/v1/groups/" + g["group_id"]
    assert g["public"] is False
    # Private: not listed, not joined.
    assert client.get("/v1/public-groups", headers=bob.auth).json()["groups"] == []
    assert client.post(path + "/join", headers=bob.auth).status_code == 404

    # Only the owner makes it public.
    assert client.put(path + "/public", headers=bob.auth, json={"public": True}).status_code == 404
    made = client.put(path + "/public", headers=alice.auth, json={"public": True})
    assert made.status_code == 200 and made.json()["public"] is True
    listed = client.get("/v1/public-groups", headers=bob.auth).json()
    assert [x["title"] for x in listed["groups"]] == ["ULTRA OS lounge"]
    entry = listed["groups"][0]
    assert entry["member_count"] == 1 and entry["joined"] is False and entry["owner"] == alice.user_id
    assert entry["conversation"] == "group:" + g["group_id"]
    assert listed["max_members"] == 256
    assert client.get("/v1/public-groups?q=lounge", headers=bob.auth).json()["groups"][0]["group_id"] == g["group_id"]
    assert client.get("/v1/public-groups?q=nothing", headers=bob.auth).json()["groups"] == []
    assert client.get("/v1/public-groups?q=%25", headers=bob.auth).json()["groups"] == []   # % is a letter here
    assert client.get("/v1/public-groups").status_code == 401                             # signed in only

    # Bob joins: everyone in it is told, and he can write to them.
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        a.receive_json()
        joined = client.post(path + "/join", headers=bob.auth)
        assert joined.status_code == 200 and bob.user_id in joined.json()["members"]
        frame = a.receive_json()
        assert frame["type"] == "group.update" and bob.user_id in frame["group"]["members"]
    assert client.post(path + "/join", headers=bob.auth).status_code == 200            # again: the same
    assert client.get("/v1/public-groups", headers=bob.auth).json()["groups"][0]["joined"] is True
    copy = {"to": alice.user_id, "device": main_of(alice.user_id), "message_id": "p-1", "conversation": g["conversation"], "envelope": "E"}
    assert client.post("/v1/messages", headers=bob.auth, json={"messages": [copy]}).status_code == 200

    # Removed by the owner: may join again. Blocked: not back by Join, nor
    # added by another member - until unblocked.
    assert client.post(path + "/join", headers=eve.auth).status_code == 200
    assert client.delete("%s/members/%s" % (path, eve.user_id), headers=alice.auth).status_code == 200
    assert client.post(path + "/join", headers=eve.auth).status_code == 200
    assert client.put("%s/blocked/%s" % (path, eve.user_id), headers=alice.auth).status_code == 200
    assert eve.user_id not in client.get(path, headers=alice.auth).json()["members"]
    refused = client.post(path + "/join", headers=eve.auth)
    assert refused.status_code == 403 and refused.json()["error"] == "banned"
    assert client.post(path + "/members", headers=bob.auth, json={"user_id": eve.user_id}).status_code == 403
    assert client.delete("%s/members/%s" % (path, bob.user_id), headers=bob.auth).status_code == 200
    assert client.post(path + "/join", headers=bob.auth).status_code == 200

    # Private again: off the list; its members stay.
    assert client.put(path + "/public", headers=alice.auth, json={"public": False}).json()["public"] is False
    assert client.get("/v1/public-groups", headers=eve.auth).json()["groups"] == []
    assert bob.user_id in client.get(path, headers=alice.auth).json()["members"]
    assert other["group_id"] not in [x["group_id"] for x in client.get("/v1/public-groups", headers=eve.auth).json()["groups"]]


def test_a_group_has_a_description_and_its_owner_blocks(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    eve = Person(client, "Eve").join()
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [bob.user_id]}).json()
    path = "/v1/groups/" + g["group_id"]
    assert g["description"] == ""
    # A private group: any member changes the description; the name stays.
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        a.receive_json()
        r = client.patch(path, headers=bob.auth, json={"description": "  Our weekly planning  "})
        assert r.status_code == 200 and r.json()["description"] == "Our weekly planning"
        assert r.json()["title"] == "Team"
        frame = a.receive_json()
        assert frame["type"] == "group.update" and frame["group"]["description"] == "Our weekly planning"
    assert client.patch(path, headers=bob.auth, json={"description": "x" * 501}).status_code == 422
    # A public one: the owner's alone; the directory shows the description.
    client.put(path + "/public", headers=alice.auth, json={"public": True})
    assert client.patch(path, headers=bob.auth, json={"description": "Mine"}).status_code == 403
    assert client.patch(path, headers=alice.auth, json={"title": "Open team", "description": "All welcome"}).status_code == 200
    listed = client.get("/v1/public-groups", headers=eve.auth).json()["groups"][0]
    assert listed["title"] == "Open team" and listed["description"] == "All welcome"

    # Blocking: the owner's; listed for the owner; a member blocked is out.
    blocked = "%s/blocked/%s" % (path, bob.user_id)
    assert client.put("%s/blocked/%s" % (path, alice.user_id), headers=bob.auth).status_code == 403
    assert client.put("%s/blocked/%s" % (path, alice.user_id), headers=alice.auth).status_code == 400
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        b.receive_json()
        assert client.put(blocked, headers=alice.auth).status_code == 200
        frame = b.receive_json()
        assert frame["type"] == "group.update" and frame["group"].get("removed") is True
    assert [u["user_id"] for u in client.get(path + "/blocked", headers=alice.auth).json()["blocked"]] == [bob.user_id]
    assert client.get(path + "/blocked", headers=eve.auth).status_code == 404       # not a member
    assert client.post(path + "/join", headers=bob.auth).status_code == 403
    # Someone not in it can be blocked ahead.
    assert client.put("%s/blocked/%s" % (path, eve.user_id), headers=alice.auth).status_code == 200
    assert client.post(path + "/join", headers=eve.auth).status_code == 403
    # Unblocked: may join again.
    assert client.delete(blocked, headers=alice.auth).status_code == 200
    assert client.post(path + "/join", headers=bob.auth).status_code == 200
    assert [u["user_id"] for u in client.get(path + "/blocked", headers=alice.auth).json()["blocked"]] == [eve.user_id]


def test_a_public_group_holds_more_and_limits_posting(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), max_public_group_members=4,
                        public_posts_per_minute=3)
    with TestClient(create_app(settings)) as client:
        owner = Person(client, "Owner").join()
        people = [Person(client, "P%d" % i).join() for i in range(4)]
        g = client.post("/v1/groups", headers=owner.auth, json={"title": "Open", "members": []}).json()
        path = "/v1/groups/" + g["group_id"]
        client.put(path + "/public", headers=owner.auth, json={"public": True})
        for p in people[:3]:
            assert client.post(path + "/join", headers=p.auth).status_code == 200
        full = client.post(path + "/join", headers=people[3].auth)
        assert full.status_code == 400 and full.json()["error"] == "too_many_members"

        def post(message_id: str):
            copies = [{"to": p.user_id, "device": main_of(p.user_id), "message_id": message_id, "conversation": g["conversation"],
                       "envelope": "E"} for p in people[:3]]
            return client.post("/v1/messages", headers=owner.auth, json={"messages": copies})
        for i in range(3):
            assert post("m-%d" % i).status_code == 200
        assert post("m-1").status_code == 200                 # the same message again: not another
        assert post("c-file-1").status_code == 200            # a file's part: not counted
        slow = post("m-3")
        assert slow.status_code == 429 and slow.json()["error"] == "slow_down"


def test_signalling_is_forwarded_untouched(client):
    alice = Person(client, "Alice").join()
    bob = Person(client, "Bob").join()
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a, \
            client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        a.receive_json()
        b.receive_json()
        a.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s1",
                     "payload": {"sdp": "v=0...", "sig": "..."}})
        frame = b.receive_json()
        while frame["type"] == "presence":
            frame = b.receive_json()
        assert frame == {"type": "signal", "from": alice.user_id, "kind": "offer", "session": "s1",
                         "payload": {"sdp": "v=0...", "sig": "..."}}
        b.send_json({"type": "typing", "to": alice.user_id, "conversation": bob.user_id, "typing": True})
        frame = a.receive_json()
        while frame["type"] == "presence":
            frame = a.receive_json()
        assert frame["type"] == "typing" and frame["typing"] is True
        a.send_json({"type": "signal", "to": "0" * 32, "kind": "offer", "session": "s2", "payload": ""})
        assert a.receive_json() == {"type": "signal.undeliverable", "to": "0" * 32, "session": "s2"}
        a.send_json({"type": "signal", "to": bob.user_id, "kind": "rm -rf", "payload": ""})
        assert a.receive_json()["error"] == "unknown_frame"


def test_a_websocket_without_a_session_is_refused(client):
    from starlette.websockets import WebSocketDisconnect
    with pytest.raises(WebSocketDisconnect):
        with client.websocket_connect("/v1/ws") as ws:
            ws.receive_json()


def test_healthz_says_whether_calls_get_stun_and_turn(client, tmp_path):
    assert client.get("/healthz").json()["calls"] == {"stun": True, "turn": True}
    bare = Settings(database=str(tmp_path / "bare.sqlite3"))
    with TestClient(create_app(bare)) as c:
        body = c.get("/healthz").json()
    assert body["status"] == "ok" and body["calls"] == {"stun": False, "turn": False}
    assert "secret" not in str(body) and "turn.example.org" not in str(body)


def test_turn_credentials_are_short_lived_hmac(client):
    import hashlib
    import hmac
    alice = Person(client, "Alice").join()
    r = client.get("/v1/turn-credentials", headers=alice.auth).json()
    stun, turn = r["ice_servers"]
    assert stun == {"url": "stun:stun.example.org:3478"}
    assert turn["username"].endswith(":" + alice.user_id)
    expected = base64.b64encode(hmac.new(b"s3cret", turn["username"].encode(), hashlib.sha1).digest()).decode()
    assert turn["credential"] == expected and r["ttl"] > 0


def test_telegram_credentials_go_to_signed_in_users_only(client, tmp_path):
    alice = Person(client, "Alice").join()
    assert client.get("/v1/telegram-credentials").status_code == 401
    r = client.get("/v1/telegram-credentials", headers=alice.auth)
    assert r.status_code == 200
    assert r.json() == {"api_id": 1017053, "api_hash": "0123456789abcdef0123456789abcdef"}

    # A relay without them says so, and does not hand out half a pair.
    bare = Settings(database=str(tmp_path / "bare.sqlite3"), telegram_api_id=1017053)
    with TestClient(create_app(bare)) as c:
        bob = Person(c, "Bob").join()
        r = c.get("/v1/telegram-credentials", headers=bob.auth)
        assert r.status_code == 404 and r.json()["error"] == "not_configured"


def test_telegram_credentials_come_from_the_environment(monkeypatch):
    monkeypatch.setenv("CHATCUBE_RELAY_TELEGRAM_API_ID", "1017053")
    monkeypatch.setenv("CHATCUBE_RELAY_TELEGRAM_API_HASH", " 0123456789abcdef0123456789abcdef ")
    s = Settings.from_environment()
    assert s.telegram_api_id == 1017053 and s.telegram_api_hash == "0123456789abcdef0123456789abcdef"
    monkeypatch.setenv("CHATCUBE_RELAY_TELEGRAM_API_ID", "")
    assert Settings.from_environment().telegram_api_id == 0


# ---- confirming the e-mail and phone; account recovery ------------------------

import io
import json
import os
import re
import threading
import time as _time
import urllib.parse
import urllib.request

from cryptography.hazmat.primitives.serialization import NoEncryption, PrivateFormat


@pytest.fixture
def recovering(tmp_path):
    """A relay that offers recovery, its e-mail and SMS going to an outbox file."""
    outbox = tmp_path / "outbox.jsonl"
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(outbox),
                        recovery_key=base64.b64encode(os.urandom(32)).decode(), **PLANS)
    with TestClient(create_app(settings)) as c:
        c.outbox = outbox
        yield c


def sent(client, channel: str, to: str, count: int = 1, timeout: float = 5.0) -> list[dict]:
    """The messages to `to` on `channel`, once at least `count` are there
    (most are sent on a worker thread after the answer)."""
    deadline = _time.time() + timeout
    while True:
        found = []
        if client.outbox.exists():
            for line in client.outbox.read_text().splitlines():
                entry = json.loads(line)
                if entry["channel"] == channel and entry["to"] == to:
                    found.append(entry)
        if len(found) >= count or _time.time() > deadline:
            return found
        _time.sleep(0.05)


def code_in(entry: dict) -> str:
    return re.search(r"\b(\d{6})\b", entry.get("subject", "") + " " + entry["text"]).group(1)


def link_in(entry: dict) -> str:
    """The path and query of the link in an e-mail (the test client's host is
    the relay's own address)."""
    url = re.search(r"https?://\S+", entry["text"]).group(0)
    parts = urllib.parse.urlsplit(url)
    return parts.path + "?" + parts.query


def token_of(link: str) -> str:
    return urllib.parse.parse_qs(urllib.parse.urlsplit(link).query)["token"][0]


def secret_of(person: Person) -> str:
    seed = person.key.private_bytes(Encoding.Raw, PrivateFormat.Raw, NoEncryption())
    return base64.b64encode(seed + person.public).decode()


def confirmed(client, person: Person, email: str) -> None:
    """`email` given and confirmed by the link e-mailed to it."""
    r = client.put("/v1/profile", headers=person.auth, json={"email": email})
    assert r.status_code == 200 and r.json()["sent"] == ["email"], r.text
    assert not r.json()["email_verified"]
    page = client.get(link_in(sent(client, "email", email)[-1]))
    assert page.status_code == 200 and "is confirmed" in page.text, page.text
    assert client.get("/v1/profile", headers=person.auth).json()["email_verified"]


def chatting(client, name: str, **more) -> Person:
    """An ID that confirmed its e-mail address: on a relay that sends e-mail,
    only such a one chats."""
    person = Person(client, name).join(**more)
    confirmed(client, person, re.sub(r"\W+", "", name).lower() + "@example.net")
    return person


def with_recovery(client, person: Person, email: str = "erin@example.org") -> None:
    confirmed(client, person, email)
    r = client.put("/v1/recovery/escrow", headers=person.auth, json={"secret_key": secret_of(person)})
    assert r.status_code == 200 and r.json()["recovery_enabled"], r.text


def test_an_address_is_confirmed_by_the_link_e_mailed_to_it(recovering):
    erin = Person(recovering, "Erin").join()
    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org"})
    assert r.json()["sent"] == ["email"] and not r.json()["email_verified"]
    assert r.json()["recovery_available"] and not r.json()["recovery_enabled"]
    mail = sent(recovering, "email", "erin@example.org")[-1]
    assert "confirm" in mail["subject"]
    link = link_in(mail)
    assert link.startswith("/confirm-email?token=")
    # No code to type for the address: the link it is.
    assert recovering.post("/v1/profile/verify", headers=erin.auth,
                           json={"channel": "email", "code": "123456"}).status_code == 400
    # A made-up link confirms nothing.
    bad = recovering.get("/confirm-email?token=" + "x" * 43)
    assert bad.status_code == 410 and "does not work" in bad.text
    assert recovering.get("/confirm-email").status_code == 410
    page = recovering.get(link)
    assert page.status_code == 200 and page.headers["content-type"].startswith("text/html")
    assert "is confirmed" in page.text and "erin@example.org" in page.text
    assert recovering.get("/v1/profile", headers=erin.auth).json()["email_verified"]
    # The link is good once.
    assert recovering.get(link).status_code == 410
    # Changing the address takes the confirmation away and e-mails the new one.
    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.net"})
    assert not r.json()["email_verified"] and r.json()["sent"] == ["email"]
    first = link_in(sent(recovering, "email", "erin@example.net")[-1])
    # The name alone sends nothing.
    assert recovering.put("/v1/profile", headers=erin.auth, json={"display_name": "Erin K."}).json()["sent"] == []
    # Asking again sends a new link, and the earlier one stops working.
    assert recovering.post("/v1/profile/verify/resend", headers=erin.auth,
                           json={"channel": "email"}).json()["sent"] == ["email"]
    second = link_in(sent(recovering, "email", "erin@example.net", 2)[-1])
    assert second != first and recovering.get(first).status_code == 410
    # A link for an address since changed confirms nothing.
    recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.com"})
    assert recovering.get(second).status_code == 410
    assert not recovering.get("/v1/profile", headers=erin.auth).json()["email_verified"]
    # Only so many an hour.
    for _ in range(5):
        r = recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "email"})
    assert r.status_code == 429


def test_the_pages_escape_what_they_show(recovering):
    erin = Person(recovering, "<b>Erin</b>").join()
    recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org"})
    page = recovering.get(link_in(sent(recovering, "email", "erin@example.org")[-1]))
    assert "&lt;b&gt;Erin&lt;/b&gt;" in page.text and "<b>Erin</b>" not in page.text


def test_the_phone_is_confirmed_by_a_code(recovering):
    erin = with_plan(recovering, Person(recovering, "Erin").join())
    r = recovering.put("/v1/profile", headers=erin.auth, json={"phone": "+49 151 2345 6789"})
    assert r.json()["sent"] == ["phone"]
    code = code_in(sent(recovering, "phone", "+4915123456789")[-1])
    wrong = "000000" if code != "000000" else "111111"
    assert recovering.post("/v1/profile/verify", headers=erin.auth,
                           json={"channel": "phone", "code": wrong}).status_code == 400
    r = recovering.post("/v1/profile/verify", headers=erin.auth, json={"channel": "phone", "code": code})
    assert r.status_code == 200 and r.json()["phone_verified"]
    assert recovering.post("/v1/profile/verify", headers=erin.auth,
                           json={"channel": "phone", "code": code}).status_code == 400


def test_a_code_that_could_not_be_sent_is_said(recovering):
    erin = with_plan(recovering, Person(recovering, "Erin").join())
    # Nothing can be written where the SMS go: none goes out.
    recovering.outbox.mkdir()
    r = recovering.put("/v1/profile", headers=erin.auth, json={"phone": "+49 151 2345 6789"})
    assert r.status_code == 200 and r.json()["sent"] == [] and r.json()["phone_code_failed"]
    assert r.json()["phone"] == "+49 151 2345 6789"             # saved all the same
    # Said whenever the owner looks, not only then.
    assert recovering.get("/v1/profile", headers=erin.auth).json()["phone_code_failed"]
    r = recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "phone"})
    assert r.status_code == 503 and r.json()["error"] == "not_sent"
    assert "could not be sent" in r.json()["error_description"]
    # What else is saved leaves it as it is.
    assert recovering.put("/v1/profile", headers=erin.auth, json={"display_name": "Erin K."}).json()["phone_code_failed"]
    # Sent again once it can be: a code to type.
    recovering.outbox.rmdir()
    r = recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "phone"})
    assert r.status_code == 200 and r.json()["sent"] == ["phone"] and not r.json()["phone_code_failed"]
    code = code_in(sent(recovering, "phone", "+4915123456789")[-1])
    r = recovering.post("/v1/profile/verify", headers=erin.auth, json={"channel": "phone", "code": code})
    assert r.json()["phone_verified"] and not r.json()["phone_code_failed"]


def test_a_link_that_could_not_be_sent_is_said(recovering):
    erin = Person(recovering, "Erin").join()
    recovering.outbox.mkdir()                                   # nothing can be written there: no e-mail goes out
    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org"})
    assert r.status_code == 200 and r.json()["sent"] == [] and r.json()["email_link_failed"]
    assert r.json()["email"] == "erin@example.org"              # saved all the same
    assert not r.json()["phone_code_failed"]                    # there is no number
    assert recovering.get("/v1/profile", headers=erin.auth).json()["email_link_failed"]
    r = recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "email"})
    assert r.status_code == 503 and r.json()["error"] == "not_sent"
    assert "e-mail" in r.json()["error_description"] and "could not be sent" in r.json()["error_description"]
    # Sent again once it can be: a link to open.
    recovering.outbox.rmdir()
    r = recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "email"})
    assert r.status_code == 200 and r.json()["sent"] == ["email"] and not r.json()["email_link_failed"]
    link = link_in(sent(recovering, "email", "erin@example.org")[-1])
    assert recovering.get(link).status_code == 200
    r = recovering.get("/v1/profile", headers=erin.auth)
    assert r.json()["email_verified"] and not r.json()["email_link_failed"]


def test_link_and_code_are_waited_for_together(recovering, monkeypatch):
    both = threading.Barrier(2, timeout=5)                      # broken unless the two are under way at once

    def slow(self, to, *text):
        both.wait()
        return "@" not in to

    monkeypatch.setattr(Notifier, "send_email", slow)
    monkeypatch.setattr(Notifier, "send_sms", slow)
    erin = with_plan(recovering, Person(recovering, "Erin").join())
    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org", "phone": "+4915123456789"})
    assert r.json()["sent"] == ["phone"] and r.json()["email_link_failed"] and not r.json()["phone_code_failed"]


def test_a_slow_mail_server_is_no_failure_until_it_is_one(recovering, monkeypatch):
    # Not answered for longer than the relay waits: on its way, as far as
    # anyone knows. How it ends is kept - of the newest link alone.
    monkeypatch.setattr(relay_app, "SEND_WAIT_SECONDS", 0.05)
    ends = []

    def slow(self, to, subject, text):
        n = len(ends)
        ends.append(threading.Event())
        ends[n].wait(5)
        return n == 1                                           # the second alone goes out

    monkeypatch.setattr(Notifier, "send_email", slow)
    erin = Person(recovering, "Erin").join()

    def failed():
        return recovering.get("/v1/profile", headers=erin.auth).json()["email_link_failed"]

    def again():
        return recovering.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "email"})

    def settles(to):
        for _ in range(100):
            if failed() is to:
                return True
            _time.sleep(0.02)
        return False

    r = recovering.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org"})
    assert r.json()["sent"] == ["email"] and not r.json()["email_link_failed"]
    assert again().status_code == 200                           # a second, while the first is under way
    ends[1].set()
    _time.sleep(0.1)
    ends[0].set()                                               # the first fails after it: nobody waits for that one
    _time.sleep(0.2)
    assert not failed()
    assert again().status_code == 200
    ends[2].set()
    assert settles(True)


def test_what_is_kept_of_a_code_is_about_the_number_there_now(recovering):
    erin = with_plan(recovering, Person(recovering, "Erin").join())
    recovering.outbox.mkdir()
    assert recovering.put("/v1/profile", headers=erin.auth, json={"phone": "+4915123456789"}).json()["phone_code_failed"]
    recovering.outbox.rmdir()
    r = recovering.put("/v1/profile", headers=erin.auth, json={"phone": "+4915100000000"})
    assert r.json()["sent"] == ["phone"] and not r.json()["phone_code_failed"]
    # The answer about the number before comes late: it says nothing about this one.
    store = recovering.app.state.store
    store.note_confirmation(erin.user_id, "phone", "+4915123456789", sent=False)
    assert not store.get_contacts(erin.user_id).phone_code_failed
    # The same for an address: a new one starts anew.
    store.set_contacts(erin.user_id, "erin@example.org", None)
    store.note_confirmation(erin.user_id, "email", "erin@example.org", sent=False)
    assert store.get_contacts(erin.user_id).email_link_failed
    store.set_contacts(erin.user_id, "erin@example.com", None)
    store.note_confirmation(erin.user_id, "email", "erin@example.org", sent=False)
    assert not store.get_contacts(erin.user_id).email_link_failed
    # No number, nothing that failed.
    recovering.outbox.unlink()
    recovering.outbox.mkdir()
    assert recovering.put("/v1/profile", headers=erin.auth, json={"phone": "+4915111111111"}).json()["phone_code_failed"]
    assert not recovering.put("/v1/profile", headers=erin.auth, json={"phone": ""}).json()["phone_code_failed"]


def test_what_budgetsms_refuses_reaches_the_owner(tmp_path, monkeypatch):
    waited = []

    def refuses(url, timeout):
        waited.append(timeout)
        return io.BytesIO(b"ERR 1001")

    monkeypatch.setattr(urllib.request, "urlopen", refuses)
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), sms="budgetsms", budgetsms_username="u",
                        budgetsms_userid="1", budgetsms_handle="h", **PLANS)
    with TestClient(create_app(settings)) as c:
        erin = with_plan(c, Person(c, "Erin").join())
        r = c.put("/v1/profile", headers=erin.auth, json={"phone": "+4915123456789"})
        assert r.json()["phone_codes_available"] and r.json()["phone_code_failed"] and r.json()["sent"] == []
        # The reason is the operator's, in the log.
        r = c.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "phone"})
        assert r.json()["error"] == "not_sent" and "credit" not in r.text and "1001" not in r.text
    assert waited and max(waited) < 30                          # ChatCube waits 30 seconds for an answer


def test_a_relay_without_sms_says_that_and_not_that_one_failed(tmp_path):
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3")))) as c:
        erin = Person(c, "Erin").join()
        r = c.put("/v1/profile", headers=erin.auth, json={"phone": "+4915123456789"})
        assert not r.json()["phone_codes_available"] and not r.json()["phone_code_failed"]
        r = c.post("/v1/profile/verify/resend", headers=erin.auth, json={"channel": "phone"})
        assert r.status_code == 503 and r.json()["error"] == "not_configured"


def test_recovery_by_the_e_mailed_link_hands_the_key_back(recovering):
    erin = Person(recovering, "Erin").join()
    # Not before the address is confirmed, and only Erin's own key.
    assert recovering.put("/v1/recovery/escrow", headers=erin.auth,
                          json={"secret_key": secret_of(erin)}).status_code == 409
    confirmed(recovering, erin, "erin@example.org")
    mallory = Person(recovering, "Mallory").join()
    assert recovering.put("/v1/recovery/escrow", headers=erin.auth,
                          json={"secret_key": secret_of(mallory)}).status_code == 400
    r = recovering.put("/v1/recovery/escrow", headers=erin.auth, json={"secret_key": secret_of(erin)})
    assert r.status_code == 200 and r.json()["recovery_enabled"]
    # The copy at rest is not the key.
    raw = recovering.app.state.store._db.execute("SELECT sealed FROM escrow").fetchone()[0]
    assert base64.b64decode(secret_of(erin)) not in bytes(raw)

    # On another computer, by the address written another way.
    start = recovering.post("/v1/recovery/start", json={"address": " Erin@Example.ORG "})
    assert start.status_code == 200, start.text
    rid, poll = start.json()["recovery_id"], start.json()["poll_token"]
    assert start.json()["expires_in"] == 30 * 60
    ask = {"recovery_id": rid, "poll_token": poll}
    # Pending until the link is approved.
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 202
    mail = sent(recovering, "email", "erin@example.org", 2)[-1]
    assert "recover" in mail["subject"]
    link = link_in(mail)
    # Opening the link only asks - as a mail scanner would, twice.
    for _ in range(2):
        page = recovering.get(link)
        assert page.status_code == 200 and 'method="post"' in page.text and "Erin" in page.text
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 202
    # Without the poll token, nobody else gets anything.
    assert recovering.post("/v1/recovery/poll",
                           json={"recovery_id": rid, "poll_token": "y" * 43}).status_code == 410
    # Approved on the page.
    done = recovering.post("/recover", data={"token": token_of(link)})
    assert done.status_code == 200 and "on its way" in done.text
    r = recovering.post("/v1/recovery/poll", json=ask)
    assert r.status_code == 200, r.text
    body = r.json()
    assert body["user_id"] == erin.user_id and body["secret_key"] == secret_of(erin)
    assert body["email"] == "erin@example.org" and body["display_name"] == "Erin"
    # The key alone signs nobody in: the computer that has it now is not on
    # the list of Erin's devices...
    new = erin.elsewhere()
    assert new.try_login().json()["error"] == "unknown_device"
    # ...until it has written itself there as the main device - which, with
    # nobody signed in, takes the token the recovery gave.
    entry = new.device_entry("main", new.device_id, new.device_b64)
    for without in ({}, {"main_token": "x" * 43}, {"main_token": poll}):
        r = recovering.post("/v1/devices", json={"user_id": erin.user_id, "entry": entry, **without})
        assert r.status_code == 401, r.text
    # The token is for a main device, not for any entry the ID's key signs.
    spy = Person(recovering, "Spy")
    added = new.device_entry("add", spy.device_id, spy.device_b64)
    assert recovering.post("/v1/devices", json={"user_id": erin.user_id, "entry": added,
                                                "main_token": body["main_token"]}).status_code == 401
    # Nor for somebody else's list.
    theirs = mallory.elsewhere()
    assert recovering.post("/v1/devices", json={
        "user_id": mallory.user_id, "entry": theirs.device_entry("main", theirs.device_id, theirs.device_b64),
        "main_token": body["main_token"]}).status_code == 401
    r = recovering.post("/v1/devices", json={"user_id": erin.user_id, "entry": entry,
                                             "main_token": body["main_token"]})
    assert r.status_code == 200 and r.json()["main"] == new.device_id, r.text
    new.devices = devices.apply(erin.user_id, erin.public, devices.clean(entry), new.devices)
    new.login()
    assert recovering.get("/v1/contacts", headers=new.auth).status_code == 200
    # The computer it replaced is out, though it has the ID's key still: its
    # session ended, and it signs in no more.
    assert recovering.get("/v1/contacts", headers=erin.auth).status_code == 401
    assert erin.try_login().json()["error"] == "device_removed"
    # Once: the token does not write a second main device.
    again = erin.elsewhere()
    again.devices = new.devices
    assert recovering.post("/v1/devices", json={
        "user_id": erin.user_id, "entry": again.device_entry("main", again.device_id, again.device_b64),
        "main_token": body["main_token"]}).status_code == 401
    # The owner is told.
    assert any("recovered" in e["subject"] for e in sent(recovering, "email", "erin@example.org", 3))
    # And it is spent: the key once, the link once.
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 410
    assert recovering.post("/recover", data={"token": token_of(link)}).status_code == 410
    assert recovering.get(link).status_code == 410


def test_recovery_does_not_tell_whether_an_address_is_known(recovering):
    erin = Person(recovering, "Erin").join()
    with_recovery(recovering, erin)
    known = recovering.post("/v1/recovery/start", json={"address": "erin@example.org"})
    unknown = recovering.post("/v1/recovery/start", json={"address": "nobody@example.org"})
    assert known.status_code == unknown.status_code == 200
    assert set(known.json()) == set(unknown.json())
    assert known.json()["expires_in"] == unknown.json()["expires_in"]
    # Nothing goes to an address nobody has; that recovery stays pending until it expires.
    assert sent(recovering, "email", "nobody@example.org", timeout=0.5) == []
    assert recovering.post("/v1/recovery/poll", json={
        "recovery_id": unknown.json()["recovery_id"], "poll_token": unknown.json()["poll_token"]}).status_code == 202
    # A link does not approve another recovery.
    link = link_in(sent(recovering, "email", "erin@example.org", 2)[-1])
    recovering.post("/recover", data={"token": token_of(link)})
    assert recovering.post("/v1/recovery/poll", json={
        "recovery_id": unknown.json()["recovery_id"], "poll_token": unknown.json()["poll_token"]}).status_code == 202


def test_a_recovery_expires(recovering, monkeypatch):
    erin = Person(recovering, "Erin").join()
    with_recovery(recovering, erin)
    start = recovering.post("/v1/recovery/start", json={"address": "erin@example.org"}).json()
    link = link_in(sent(recovering, "email", "erin@example.org", 2)[-1])
    later = _time.time() + 31 * 60
    monkeypatch.setattr(_time, "time", lambda: later)
    assert recovering.get(link).status_code == 410
    assert recovering.post("/recover", data={"token": token_of(link)}).status_code == 410
    assert recovering.post("/v1/recovery/poll", json={
        "recovery_id": start["recovery_id"], "poll_token": start["poll_token"]}).status_code == 410


def test_starting_recoveries_is_rate_limited(recovering):
    # Five an hour for one address...
    for n in range(5):
        assert recovering.post("/v1/recovery/start", json={"address": "a@example.org"}).status_code == 200
    assert recovering.post("/v1/recovery/start", json={"address": "a@example.org"}).status_code == 429
    # ...and more from one network address, which many people may share -
    # the refused one above was not counted against it.
    for n in range(25):
        r = recovering.post("/v1/recovery/start", json={"address": f"p{n}@example.org"})
        assert r.status_code == 200, (n, r.text)
    assert recovering.post("/v1/recovery/start", json={"address": "q@example.org"}).status_code == 429


def test_approving_takes_the_relay_s_own_page(recovering):
    erin = Person(recovering, "Erin").join()
    with_recovery(recovering, erin)
    start = recovering.post("/v1/recovery/start", json={"address": "erin@example.org"}).json()
    ask = {"recovery_id": start["recovery_id"], "poll_token": start["poll_token"]}
    token = token_of(link_in(sent(recovering, "email", "erin@example.org", 2)[-1]))
    # A form on another site, a sandboxed one ("null"), a browser that says cross-site: refused,
    # and the link still good.
    for headers in ({"Origin": "https://evil.example"}, {"Origin": "null"},
                    {"Sec-Fetch-Site": "cross-site"}, {"Origin": "http://testserver", "Sec-Fetch-Site": "same-site"}):
        r = recovering.post("/recover", data={"token": token}, headers=headers)
        assert r.status_code == 403 and "Not approved" in r.text, headers
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 202
    # The relay's own page.
    r = recovering.post("/recover", data={"token": token},
                        headers={"Origin": "http://testserver", "Sec-Fetch-Site": "same-origin"})
    assert r.status_code == 200 and "on its way" in r.text
    assert recovering.post("/v1/recovery/poll", json=ask).status_code == 200


def test_the_public_address_is_an_origin_of_its_own(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), outbox=str(tmp_path / "outbox.jsonl"),
                        recovery_key=base64.b64encode(os.urandom(32)).decode(),
                        public_url="https://relay.example.org")
    with TestClient(create_app(settings)) as c:
        c.outbox = tmp_path / "outbox.jsonl"
        erin = Person(c, "Erin").join()
        c.put("/v1/profile", headers=erin.auth, json={"email": "erin@example.org"})
        link = sent(c, "email", "erin@example.org")[-1]["text"]
        assert "https://relay.example.org/confirm-email?token=" in link
        assert c.post("/recover", data={"token": "x" * 43},
                      headers={"Origin": "https://relay.example.org"}).status_code == 410     # not 403


def test_what_cannot_be_used_any_more_is_deleted(tmp_path):
    path = str(tmp_path / "relay.sqlite3")
    store = Store(path)
    long_ago = int(_time.time()) - 40 * 24 * 3600    # send counts are kept for the limits of a month
    db = store._db
    store.add_user("u1", bytes(32), "Erin")
    store.put_link("live", "confirm", "u1", "e@example.org", 3600)
    store.put_link("used", "recover", "u1", "e@example.org", 3600, "r-used")
    store.use_link("used")
    db.execute("INSERT INTO links(token_digest, purpose, user_id, email, expires_at) "
               "VALUES ('old', 'confirm', 'u1', 'e@example.org', ?)", (long_ago,))
    store.start_recovery("r-live", "u1", "poll-live", 3600, "?")
    db.execute("INSERT INTO recoveries(recovery_id, user_id, poll_digest, expires_at) VALUES ('r-old', 'u1', 'd', ?)",
               (long_ago,))
    store.put_code("live", "123456", 600)
    db.execute("INSERT INTO codes(key, digest, expires_at) VALUES ('old', 'd', ?)", (long_ago,))
    store.note_send("k")
    db.execute("INSERT INTO sends(key, at) VALUES ('k', ?)", (long_ago,))
    db.execute("INSERT INTO sessions(token_hash, user_id, expires_at) VALUES ('old', 'u1', ?)", (long_ago,))
    store.close()
    # Opening the relay tidies up what expired while it was down.
    settings = Settings(database=path)
    with TestClient(create_app(settings)) as c:
        live = c.app.state.store
        assert live.find_link("live", "confirm") is not None
        assert live.get_recovery("r-live") is not None and live.get_recovery("r-old") is None
        assert live.count_sends("k", 60 * 24 * 3600) == 1
        count = lambda table: live._db.execute(f"SELECT COUNT(*) FROM {table}").fetchone()[0]
        assert (count("links"), count("recoveries"), count("codes"), count("sessions")) == (1, 1, 1, 0)
        assert live.prune() == {"links": 0, "recoveries": 0, "codes": 0, "sends": 0, "sessions": 0, "reports": 0}


def test_recovery_turned_off_or_not_offered(recovering, client):
    erin = Person(recovering, "Erin").join()
    with_recovery(recovering, erin)
    r = recovering.delete("/v1/recovery/escrow", headers=erin.auth)
    assert r.status_code == 200 and not r.json()["recovery_enabled"]
    start = recovering.post("/v1/recovery/start", json={"address": "erin@example.org"}).json()
    # Recovery is off: no link goes out - the one e-mail is still the confirmation.
    assert len(sent(recovering, "email", "erin@example.org", 2, timeout=0.5)) == 1
    assert recovering.post("/v1/recovery/poll", json={
        "recovery_id": start["recovery_id"], "poll_token": start["poll_token"]}).status_code == 202
    # A relay without a recovery key and e-mail offers none.
    bob = Person(client, "Bob").join()
    assert client.get("/v1/profile", headers=bob.auth).json()["recovery_available"] is False
    assert client.post("/v1/recovery/start", json={"address": "bob@example.org"}).status_code == 503


# ---- contact requests and blocks (relay 1.8) ---------------------------------

def test_an_added_person_decides_who_is_let_in(client):
    alice = Person(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    with client.websocket_connect("/v1/ws", headers=bob.auth) as b, \
            client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        b.receive_json(), a.receive_json()
        added = alice.add(bob).json()
        assert added["accepted"] is True and added["accepted_you"] is False
        assert added["presence"] == "unknown"           # Bob is online; Alice is not told
        frame = b.receive_json()
        assert frame["type"] == "contact.added" and frame["contact"]["accepted"] is False
        assert client.get("/v1/contacts", headers=bob.auth).json()["contacts"][0]["accepted"] is False
        # Neither a call, a direct link nor "is typing" gets through.
        a.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s1", "payload": "P"})
        assert a.receive_json() == {"type": "signal.undeliverable", "to": bob.user_id, "session": "s1"}
        a.send_json({"type": "typing", "to": bob.user_id, "conversation": alice.user_id, "typing": True})
        a.send_json({"type": "ping"})
        assert a.receive_json() == {"type": "pong"}
        # Bob lets Alice in: she is told, and hears from now on.
        assert bob.add(alice).json()["accepted_you"] is True
        frame = a.receive_json()
        assert frame["type"] == "contact.accepted" and frame["contact"]["accepted_you"] is True
        assert frame["contact"]["presence"] == "online"
        a.send_json({"type": "signal", "to": bob.user_id, "kind": "offer", "session": "s2", "payload": "P"})
        assert b.receive_json()["session"] == "s2"


def test_presence_is_for_accepted_contacts(client):
    alice = Person(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    alice.add(bob)
    with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
        a.receive_json()
        with client.websocket_connect("/v1/ws", headers=bob.auth) as b:
            b.receive_json()
        a.send_json({"type": "ping"})
        assert a.receive_json() == {"type": "pong"}     # nothing about Bob
        # Nor when he was last online, which the relay knows by now.
        assert client.app.state.store.get_user(bob.user_id).last_seen
        for record in (contact_of(client, alice, bob), alice.add(bob).json()):
            assert record["presence"] == "unknown" and "last_seen" not in record
        bob.add(alice)
        accepted = a.receive_json()
        assert accepted["type"] == "contact.accepted" and accepted["contact"]["last_seen"]
        assert contact_of(client, alice, bob)["last_seen"]
        with client.websocket_connect("/v1/ws", headers=bob.auth):
            assert a.receive_json() == {"type": "presence", "from": bob.user_id, "status": "online"}


def test_a_client_that_knows_no_requests_is_added_as_before(client):
    alice = Person(client, "Alice").join(requests=True)
    old = Person(client, "Old").join()
    assert alice.add(old).json()["accepted_you"] is True
    assert alice.write(old, *["m%d" % i for i in range(40)]).status_code == 200
    # Its ChatCube is updated: from then on it is asked - who is in stays in.
    old.login(requests=True)
    old.login()
    bob = Person(client, "Bob").join()
    assert bob.add(old).json()["accepted_you"] is False
    assert alice.add(old).json()["accepted_you"] is True


def test_a_stranger_writes_a_few_messages_not_a_flood(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), messages_before_accepted=3, strangers_per_day=2)
    with TestClient(create_app(settings)) as client:
        mallory = Person(client, "Mallory").join()
        people = [Person(client, "P%d" % i).join(requests=True) for i in range(3)]
        assert mallory.write(people[0], "a", "b", "c").status_code == 200
        r = mallory.write(people[0], "d")
        assert r.status_code == 403 and r.json()["error"] == "not_accepted"
        assert len(client.get("/v1/messages", headers=people[0].auth).json()["messages"]) == 3
        assert mallory.write(people[1], "e").status_code == 200
        r = mallory.write(people[2], "f")
        assert r.status_code == 403 and r.json()["error"] == "too_many_requests"
        people[0].add(mallory)
        assert mallory.write(people[0], *["g%d" % i for i in range(20)]).status_code == 200


def test_who_is_blocked_reaches_nobody_and_is_not_told(client):
    alice = Person(client, "Alice").join(requests=True)
    mallory = Person(client, "Mallory").join(requests=True)
    alice.add(mallory), mallory.add(alice)
    mallory.write(alice, "before")
    assert client.put("/v1/blocks/" + mallory.user_id, headers=alice.auth).status_code == 200
    assert client.put("/v1/blocks/" + alice.user_id, headers=alice.auth).status_code == 400
    blocked = client.get("/v1/blocks", headers=alice.auth).json()["blocked"]
    assert [u["user_id"] for u in blocked] == [mallory.user_id]
    assert client.get("/v1/messages", headers=alice.auth).json()["messages"] == []
    r = mallory.write(alice, "after")
    assert r.status_code == 200 and r.json()["accepted"][0]["id"] is not None
    assert client.get("/v1/messages", headers=alice.auth).json()["messages"] == []
    assert mallory.add(alice).status_code == 200
    assert client.get("/v1/contacts", headers=alice.auth).json()["contacts"] == []
    r = client.post("/v1/groups", headers=mallory.auth, json={"title": "Come in", "members": [alice.user_id]})
    assert r.status_code == 403 and r.json()["error"] == "not_a_contact"
    # Unblocked: Mallory may ask again.
    assert client.delete("/v1/blocks/" + mallory.user_id, headers=alice.auth).status_code == 200
    mallory.write(alice, "again")
    assert len(client.get("/v1/messages", headers=alice.auth).json()["messages"]) == 1


def test_who_is_blocked_does_not_see_the_owner_online(client):
    # Not even in a private group both are in, whose other members do.
    alice = Person(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    mallory = Person(client, "Mallory").join(requests=True)
    for other in (bob, mallory):
        alice.add(other), other.add(alice)
    signed_group(client, alice, bob, mallory)
    with client.websocket_connect("/v1/ws", headers=mallory.auth) as m, \
            client.websocket_connect("/v1/ws", headers=bob.auth) as b:
        m.receive_json(), b.receive_json()
        assert m.receive_json()["from"] == bob.user_id
        with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
            a.receive_json()
            assert m.receive_json() == b.receive_json() == {
                "type": "presence", "from": alice.user_id, "status": "online"}
            client.put("/v1/blocks/" + mallory.user_id, headers=alice.auth)
            assert m.receive_json() == {"type": "presence", "from": alice.user_id, "status": "offline"}
        assert b.receive_json()["status"] == "offline"
        with client.websocket_connect("/v1/ws", headers=alice.auth) as a:
            a.receive_json()
            assert b.receive_json()["status"] == "online"
        m.send_json({"type": "ping"})
        assert m.receive_json() == {"type": "pong"}


def test_a_group_is_no_way_around_a_request(client):
    alice = Person(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    mallory = Person(client, "Mallory").join()
    for person in (alice, bob):
        assert client.post("/v1/groups", headers=mallory.auth,
                           json={"title": "Prize", "members": [person.user_id]}).status_code == 403
    bob.add(alice)
    group = client.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [bob.user_id]})
    assert group.status_code == 200
    r = client.post("/v1/groups/%s/members" % group.json()["group_id"], headers=bob.auth,
                    json={"user_id": mallory.user_id})
    assert r.status_code == 200                         # Mallory's client asks nobody


# ---- a group's signed member list (relay 1.8) --------------------------------

def signed_group(client, owner: Person, *members: Person) -> dict:
    nonce = "ab" * 16
    group_id = roster.signed_group_id(owner.user_id, nonce)
    ids = ",".join(p.user_id for p in (owner, *members))
    r = client.post("/v1/groups", headers=owner.auth, json={
        "title": "Team", "members": [m.user_id for m in members], "group_id": group_id,
        "entry": owner.entry(group_id, roster.State(), "create", ids, nonce)})
    assert r.status_code == 200, r.text
    return r.json()


def state_of(client, person: Person, group_id: str) -> roster.State:
    state = roster.State()
    log = client.get("/v1/groups/%s/log" % group_id, headers=person.auth).json()["entries"]
    for entry in log:
        state = roster.apply(group_id, entry, state)
    return state


def test_a_group_s_members_sign_who_is_in_it(client):
    alice, bob, carol, dave = (Person(client, n).join() for n in ("Alice", "Bob", "Carol", "Dave"))
    g = signed_group(client, alice, bob)
    gid = g["group_id"]
    assert g["log_seq"] == 1 and len(g["log"]) == 1 and roster.is_signed_group_id(gid)

    def post(person, action, subject="", note="", state=None):
        entry = person.entry(gid, state or state_of(client, alice, gid), action, subject, note)
        return client.post("/v1/groups/%s/log" % gid, headers=person.auth, json={"entry": entry})

    # A change without a signature is refused - the members would not take it.
    r = client.post("/v1/groups/%s/members" % gid, headers=bob.auth, json={"user_id": carol.user_id})
    assert r.status_code == 409 and r.json()["error"] == "signature_required"
    assert post(bob, "add", carol.user_id).status_code == 200
    assert set(client.get("/v1/groups/" + gid, headers=carol.auth).json()["members"]) == {
        alice.user_id, bob.user_id, carol.user_id}
    # Only the owner takes someone out or opens the group; nobody signs for another.
    assert post(bob, "remove", carol.user_id).status_code == 403
    assert post(bob, "public").status_code == 403
    forged = bob.entry(gid, state_of(client, alice, gid), "remove", carol.user_id)
    assert client.post("/v1/groups/%s/log" % gid, headers=alice.auth, json={"entry": forged}).status_code == 403
    stolen = {**alice.entry(gid, state_of(client, alice, gid), "remove", carol.user_id), "subject": bob.user_id}
    assert client.post("/v1/groups/%s/log" % gid, headers=alice.auth, json={"entry": stolen}).status_code == 400
    # Two at once: the second signs again.
    before = state_of(client, alice, gid)
    assert post(alice, "remove", carol.user_id, state=before).status_code == 200
    assert post(alice, "remove", bob.user_id, state=before).status_code == 409
    assert client.get("/v1/groups/" + gid, headers=carol.auth).status_code == 404
    # Not in it, not public: no reading of the log, no joining.
    assert client.get("/v1/groups/%s/log" % gid, headers=dave.auth).status_code == 404
    assert post(dave, "join").status_code == 404
    assert post(alice, "public").status_code == 200
    assert post(dave, "join").status_code == 200
    # Blocked: out with a signature, and not back in.
    r = client.put("/v1/groups/%s/blocked/%s" % (gid, dave.user_id), headers=alice.auth)
    assert r.status_code == 409
    entry = alice.entry(gid, state_of(client, alice, gid), "remove", dave.user_id)
    assert client.put("/v1/groups/%s/blocked/%s" % (gid, dave.user_id), headers=alice.auth,
                      json={"entry": entry}).status_code == 200
    assert post(dave, "join").status_code == 403
    # Leaving takes no signature; the list still names who left.
    assert client.delete("/v1/groups/%s/members/%s" % (gid, bob.user_id), headers=bob.auth).status_code == 200
    assert client.get("/v1/groups/" + gid, headers=alice.auth).json()["members"] == [alice.user_id]
    state = state_of(client, alice, gid)
    assert state.members == [alice.user_id, bob.user_id] and state.public


def test_a_group_s_id_belongs_to_who_made_it(client):
    alice = Person(client, "Alice").join()
    mallory = Person(client, "Mallory").join()
    nonce = "cd" * 16
    gid = roster.signed_group_id(alice.user_id, nonce)
    entry = mallory.entry(gid, roster.State(), "create", mallory.user_id, nonce)
    r = client.post("/v1/groups", headers=mallory.auth,
                    json={"title": "T", "members": [], "group_id": gid, "entry": entry})
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"


def test_an_older_group_gets_a_list(client):
    alice, bob, carol = (Person(client, n).join() for n in ("Alice", "Bob", "Carol"))
    g = client.post("/v1/groups", headers=alice.auth, json={"title": "Old", "members": [bob.user_id]}).json()
    gid = g["group_id"]
    assert g["log_seq"] == 0 and g["log"] == []

    def adopt(members, owner):
        entry = bob.entry(gid, roster.State(), "adopt", ",".join(p.user_id for p in members),
                          owner.user_id + ":private")
        return client.post("/v1/groups/%s/log" % gid, headers=bob.auth, json={"entry": entry})

    # As it is, not as Bob would like it.
    assert adopt([alice, bob, carol], alice).status_code == 409
    assert adopt([alice, bob], bob).status_code == 409
    assert adopt([alice, bob], alice).json()["log_seq"] == 1
    assert adopt([alice, bob], alice).status_code == 409
    entry = alice.entry(gid, state_of(client, alice, gid), "remove", bob.user_id)
    assert client.post("/v1/groups/%s/log" % gid, headers=alice.auth, json={"entry": entry}).status_code == 200


# ---- the keys others begin a session with (relay 1.9) ------------------------

def prekeys_of(person: Person, number: int = 1, **changed) -> dict:
    keys = {"id": f"{number:016x}", "created": 1_700_000_000_000 + number,
            "x": base64.b64encode(bytes([number]) * 32).decode(),
            "k": base64.b64encode(bytes([number]) * 1184).decode()}
    keys["sig"] = person.sign_as_device(prekey_message(user_id_for(person.device_public), keys))
    return {**keys, **changed}


def test_prekeys_are_left_for_others(client):
    alice, bob, carol = (Person(client, name).join() for name in ("Alice", "Bob", "Carol"))

    def ask(*people: Person) -> dict:
        r = client.post("/v1/prekeys/query", headers=alice.auth, json={"ids": [p.user_id for p in people]})
        assert r.status_code == 200, r.text
        return r.json()["prekeys"]

    assert ask(bob, carol) == {}                        # nobody has published any yet
    first = prekeys_of(bob)
    assert client.put("/v1/prekeys", headers=bob.auth, json={"prekeys": first}).status_code == 200
    # They are a device's: asked for by ID, answered by device.
    assert ask(bob, carol) == {bob.user_id: {bob.device_id: first}}
    # New ones - a week later, or with a clock that is behind - replace them.
    second = prekeys_of(bob, 2, created=5)
    second["sig"] = bob.sign_as_device(prekey_message(user_id_for(bob.device_public), second))
    assert client.put("/v1/prekeys", headers=bob.auth, json={"prekeys": second}).status_code == 200
    assert ask(bob) == {bob.user_id: {bob.device_id: second}}
    assert client.post("/v1/prekeys/query", json={"ids": [bob.user_id]}).status_code == 401
    assert client.post("/v1/prekeys/query", headers=alice.auth, json={"ids": ["x"] * 101}).status_code == 422


def test_prekeys_must_be_their_owners(client):
    bob, mallory = (Person(client, name).join() for name in ("Bob", "Mallory"))
    good = prekeys_of(bob)
    wrong = [
        {**good, "created": good["created"] + 1},       # not what was signed
        {**good, "sig": mallory.sign_as_device(prekey_message(user_id_for(bob.device_public), good))},
        prekeys_of(mallory),
        # Signed with the ID's key: that key signs the device list, not these.
        {**good, "sig": bob.sign(prekey_message(user_id_for(bob.device_public), good))},
        {**good, "sig": bob.sign(prekey_message(bob.user_id, good))},
        {**good, "x": "AAAA"}, {**good, "k": good["x"]}, {**good, "id": "short"}, {**good, "sig": "?"},
        {k: v for k, v in good.items() if k != "k"},
    ]
    for keys in wrong:
        assert client.put("/v1/prekeys", headers=bob.auth, json={"prekeys": keys}).status_code in (400, 422)
    short = {**good, "k": base64.b64encode(bytes(800)).decode()}
    short["sig"] = bob.sign_as_device(prekey_message(user_id_for(bob.device_public), short))
    assert client.put("/v1/prekeys", headers=bob.auth, json={"prekeys": short}).status_code == 400
    assert client.post("/v1/prekeys/query", headers=bob.auth,
                       json={"ids": [bob.user_id]}).json()["prekeys"] == {}


# ---- sign-in challenges have an end -----------------------------------------------

def test_the_challenges_waiting_have_an_end(tmp_path):
    settings = Settings(database=str(tmp_path / "relay.sqlite3"), max_challenges=50)
    with TestClient(create_app(settings)) as c:
        alice = Person(c, "Alice").join()
        waiting = c.app.state.challenges
        first = c.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
        # Anybody asks, as often as they like: the table does not grow with it.
        for _ in range(500):
            assert c.post("/v1/login/challenge", json={"user_id": alice.user_id}).status_code == 200
        assert len(waiting) == 50
        # The oldest went; the newest signs in.
        r = c.post("/v1/login", json={"user_id": alice.user_id, "device": alice.device_id, "nonce": first,
                                      "signature": alice.sign_as_device(login_message(first, alice.device_id))})
        assert r.status_code == 401 and r.json()["error"] == "invalid_challenge"
        alice.login()


def test_challenges_that_ran_out_are_dropped_without_a_search():
    waiting = relay_app.Challenges(ttl=120, most=1000)
    old = [waiting.new("u1", now=1000 + i) for i in range(10)]
    assert len(waiting) == 10
    fresh = waiting.new("u1", now=1125)                 # the first five ran out (1000..1004 + 120 < 1125)
    assert len(waiting) == 6 and waiting.pop(old[0]) is None and waiting.pop(old[5]) is not None
    assert waiting.pop(fresh) == ("u1", 1245) and waiting.pop(fresh) is None     # one attempt
