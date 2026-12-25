"""The devices of an ID: the list's rules (devices.py), and the relay keeping
and handing it out."""

from __future__ import annotations

import base64

import pytest
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat
from fastapi.testclient import TestClient

from chatcube_relay import devices
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.identity import login_message, user_id_for
from chatcube_relay.store import Store

from test_relay import Person


class Device:
    """A device's own key."""

    def __init__(self) -> None:
        self.key = Ed25519PrivateKey.generate()
        self.public = self.key.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)
        self.public_b64 = base64.b64encode(self.public).decode()
        self.id = devices.device_id_for(self.public)

    def sign(self, data: bytes) -> str:
        return base64.b64encode(self.key.sign(data)).decode()


class Owner:
    """An ID that signs its device list."""

    def __init__(self) -> None:
        self.key = Ed25519PrivateKey.generate()
        self.public = self.key.public_key().public_bytes(Encoding.Raw, PublicFormat.Raw)
        self.user_id = user_id_for(self.public)

    def sign(self, data: bytes) -> str:
        return base64.b64encode(self.key.sign(data)).decode()

    def entry(self, state: devices.State, action: str, device: Device, note: str = "", by=None,
              user_id: str | None = None) -> dict:
        """An entry after `state`, signed by the ID - or by `by`."""
        user = user_id or self.user_id
        named = action in ("main", "add")
        e = {"seq": state.seq + 1, "prev": state.head, "action": action, "device": device.id,
             "key": device.public_b64 if named else "", "at": 1_700_000_000_000, "note": note,
             "cert": self.sign(devices.cert_message(user, device.public_b64)) if named else ""}
        return {**e, "sig": (by or self).sign(devices.statement(user, e))}

    def apply(self, state: devices.State, entry: dict) -> devices.State:
        return devices.apply(self.user_id, self.public, devices.clean(entry), state)


def listed(owner: Owner, *steps: tuple) -> devices.State:
    state = devices.State()
    for action, device, *more in steps:
        state = owner.apply(state, owner.entry(state, action, device, *more))
    return state


# ---- the rules ---------------------------------------------------------------

def test_a_list_begins_with_its_main_device_and_grows_by_signed_entries():
    owner, desk, phone, laptop = Owner(), Device(), Device(), Device()
    state = listed(owner, ("main", desk))
    assert (state.seq, state.main, list(state.devices), state.removed) == (1, desk.id, [desk.id], [])
    state = listed(owner, ("main", desk), ("add", phone), ("add", laptop))
    assert state.seq == 3 and state.main == desk.id and state.linked == [phone.id, laptop.id]
    assert state.devices[phone.id] == phone.public_b64
    assert len(state.head) == 64 and state.head != listed(owner, ("main", desk), ("add", phone)).head


def test_a_device_id_is_the_start_of_its_keys_hash():
    device = Device()
    assert device.id == user_id_for(device.public)[:16] and len(device.id) == 16


def test_what_is_signed_names_the_id():
    # An entry is one ID's, and a certificate too: neither says the same for another.
    owner, desk = Owner(), Device()
    entry = owner.entry(devices.State(), "main", desk)
    assert devices.statement("a" * 32, entry) != devices.statement("b" * 32, entry)
    assert devices.entry_hash("a" * 32, entry) != devices.entry_hash("b" * 32, entry)
    assert devices.cert_message("a" * 32, desk.public_b64) != devices.cert_message("b" * 32, desk.public_b64)


@pytest.mark.parametrize("action", ["add", "remove", "leave"])
def test_nothing_comes_before_the_main_device(action):
    owner, phone = Owner(), Device()
    with pytest.raises(devices.Refused, match="no beginning"):
        owner.apply(devices.State(), owner.entry(devices.State(), action, phone, by=phone if action == "leave" else None))


def test_an_entry_follows_the_last_one():
    owner, desk, phone = Owner(), Device(), Device()
    first = listed(owner, ("main", desk))
    second = owner.entry(first, "add", phone)
    after = owner.apply(first, second)
    for stale in (devices.State(), after):            # before the list began, and said twice
        with pytest.raises(devices.Refused, match="does not follow"):
            owner.apply(stale, second)
    with pytest.raises(devices.Refused, match="does not follow"):
        owner.apply(first, {**second, "prev": "0" * 64})


def test_only_the_id_adds_a_device():
    owner, thief, desk, phone = Owner(), Owner(), Device(), Device()
    state = listed(owner, ("main", desk))
    # Signed by another ID's key, by the device itself, by the main device.
    for signer in (thief, phone, desk):
        with pytest.raises(devices.Refused, match="signature does not hold"):
            owner.apply(state, owner.entry(state, "add", phone, by=signer))
    # Another ID's entry, whole: its certificate is not this ID's.
    with pytest.raises(devices.Refused, match="certificate does not hold"):
        owner.apply(state, thief.entry(state, "add", phone, user_id=owner.user_id))
    # This ID's entry for another ID's list.
    other = Owner()
    with pytest.raises(devices.Refused):
        devices.apply(other.user_id, other.public, owner.entry(state, "add", phone), state)


def test_what_an_entry_says_cannot_be_changed_afterwards():
    owner, desk, phone, other = Owner(), Device(), Device(), Device()
    state = listed(owner, ("main", desk))
    entry = owner.entry(state, "add", phone)
    for field, value in (("at", entry["at"] + 1), ("action", "main"), ("note", "erase")):
        with pytest.raises(devices.Refused):
            owner.apply(state, {**entry, field: value})
    # Another device's key under this entry's signature.
    forged = {**entry, "device": other.id, "key": other.public_b64,
              "cert": owner.sign(devices.cert_message(owner.user_id, other.public_b64))}
    with pytest.raises(devices.Refused, match="signature does not hold"):
        owner.apply(state, forged)
    # A key that is not the named device's.
    with pytest.raises(devices.Refused, match="not the device's"):
        owner.apply(state, {**entry, "key": other.public_b64})
    # No certificate, or one for another key.
    for cert in ("", owner.sign(devices.cert_message(owner.user_id, other.public_b64))):
        with pytest.raises(devices.Refused, match="certificate does not hold"):
            owner.apply(state, {**entry, "cert": cert})


def other_spelling(key_b64: str) -> str:
    """The same 32 bytes in base64 that decodes, but is not what an encoder
    writes: the bits the last character has to spare are set."""
    alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    assert key_b64.endswith("=") and not key_b64.endswith("==")
    spare = alphabet[alphabet.index(key_b64[-2]) | 1]
    assert spare != key_b64[-2]                 # 32 bytes leave two spare bits, both 0
    return key_b64[:-2] + spare + "="


def test_a_key_is_spelt_one_way():
    owner, desk, phone = Owner(), Device(), Device()
    state = listed(owner, ("main", desk))
    entry = owner.entry(state, "add", phone)
    # Another spelling of the same key, signed and certified as it is spelt:
    # everything about it holds but the spelling. Taken, a ChatCube - which
    # writes a key one way - would check the certificate over other text
    # than the relay did.
    spelt = other_spelling(phone.public_b64)
    assert base64.b64decode(spelt, validate=True) == phone.public
    odd = {**entry, "key": spelt, "cert": owner.sign(devices.cert_message(owner.user_id, spelt))}
    odd["sig"] = owner.sign(devices.statement(owner.user_id, odd))
    with pytest.raises(devices.Refused, match="no usable key"):
        owner.apply(state, odd)
    # The same bytes without their padding: not what was signed, and refused
    # before any signature is looked at.
    with pytest.raises(devices.Refused, match="no usable key"):
        owner.apply(state, {**entry, "key": entry["key"].rstrip("=")})
    with pytest.raises(devices.Refused, match="no usable key"):
        owner.apply(state, {**entry, "key": base64.b64encode(b"short").decode()})


def test_a_device_is_listed_once():
    owner, desk, phone = Owner(), Device(), Device()
    state = listed(owner, ("main", desk), ("add", phone))
    with pytest.raises(devices.Refused, match="on the list already"):
        owner.apply(state, owner.entry(state, "add", phone))
    with pytest.raises(devices.Refused, match="on the list already"):
        owner.apply(state, owner.entry(state, "add", desk))
    with pytest.raises(devices.Refused, match="main device already"):
        owner.apply(state, owner.entry(state, "main", desk))


def test_the_id_removes_a_device_and_it_stays_out():
    owner, desk, phone = Owner(), Device(), Device()
    state = listed(owner, ("main", desk), ("add", phone))
    # Not the device's own doing under that name, nor the main device's.
    for signer in (phone, desk):
        with pytest.raises(devices.Refused, match="signature does not hold"):
            owner.apply(state, owner.entry(state, "remove", phone, by=signer))
    gone = owner.apply(state, owner.entry(state, "remove", phone, "erase"))
    assert list(gone.devices) == [desk.id] and gone.removed == [phone.id]
    for action in ("add", "main"):
        with pytest.raises(devices.NotAllowed, match="stays out"):
            owner.apply(gone, owner.entry(gone, action, phone))
    with pytest.raises(devices.Refused, match="not on the list"):
        owner.apply(gone, owner.entry(gone, "remove", phone))
    with pytest.raises(devices.Refused, match="more than it may"):
        owner.apply(state, owner.entry(state, "remove", phone, "burn"))


def test_a_device_signs_itself_out_and_no_other():
    owner, desk, phone, laptop = Owner(), Device(), Device(), Device()
    state = listed(owner, ("main", desk), ("add", phone), ("add", laptop))
    # A device cannot sign another one out, and the ID's key is not the device's.
    for signer in (laptop, owner):
        with pytest.raises(devices.Refused, match="signature does not hold"):
            owner.apply(state, owner.entry(state, "leave", phone, by=signer))
    left = owner.apply(state, owner.entry(state, "leave", phone, by=phone))
    assert left.linked == [laptop.id] and left.removed == [phone.id]
    with pytest.raises(devices.Refused, match="more than it may"):
        owner.apply(state, owner.entry(state, "leave", phone, "erase", by=phone))


def test_the_main_device_is_replaced_not_removed():
    owner, desk, phone, new = Owner(), Device(), Device(), Device()
    state = listed(owner, ("main", desk), ("add", phone))
    for action, signer in (("remove", None), ("leave", desk)):
        with pytest.raises(devices.NotAllowed, match="replaced, not taken out"):
            owner.apply(state, owner.entry(state, action, desk, by=signer))
    # A linked device becomes the main one and keeps its key; the old one is out.
    promoted = owner.apply(state, owner.entry(state, "main", phone))
    assert promoted.main == phone.id and list(promoted.devices) == [phone.id] and promoted.removed == [desk.id]
    assert promoted.devices[phone.id] == phone.public_b64
    # A new computer becomes the main one.
    replaced = owner.apply(state, owner.entry(state, "main", new))
    assert replaced.main == new.id and replaced.linked == [phone.id] and replaced.removed == [desk.id]
    # The replaced one does not come back, as main or as anything.
    for action in ("main", "add"):
        with pytest.raises(devices.NotAllowed, match="stays out"):
            owner.apply(replaced, owner.entry(replaced, action, desk))
    # Only the ID's key makes a main device: not the device that wants to be it.
    with pytest.raises(devices.Refused, match="signature does not hold"):
        owner.apply(state, owner.entry(state, "main", phone, by=phone))


def test_an_entry_has_its_fields_and_no_others():
    owner, desk = Owner(), Device()
    entry = owner.entry(devices.State(), "main", desk)
    assert devices.clean({**entry, "extra": 1}) == entry
    for broken in ("no", {**entry, "seq": "1"}, {**entry, "seq": True}, {**entry, "at": -1},
                   {**entry, "key": "x" * 300}, {k: v for k, v in entry.items() if k != "cert"}):
        with pytest.raises(devices.Refused):
            devices.clean(broken)
    with pytest.raises(devices.Refused, match="names no device"):
        owner.apply(devices.State(), {**entry, "device": "MAIN"})
    with pytest.raises(devices.Refused, match="nothing known"):
        owner.apply(devices.State(), {**entry, "action": "promote"})


def test_a_list_holds_only_so_many_devices():
    owner, desk = Owner(), Device()
    state = listed(owner, ("main", desk))
    for _ in range(devices.MAX_DEVICES - 1):
        state = owner.apply(state, owner.entry(state, "add", Device()))
    with pytest.raises(devices.Refused, match="full"):
        owner.apply(state, owner.entry(state, "add", Device()))


# ---- the relay ---------------------------------------------------------------

@pytest.fixture
def client(tmp_path):
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3"), max_devices=2))) as c:
        yield c


class Holder(Person):
    """Someone signed in to the relay, who signs their device list."""

    def __init__(self, client: TestClient, name: str) -> None:
        super().__init__(client, name)
        self.state = devices.State()

    def make(self, action: str, device: Device, note: str = "", by=None) -> dict:
        return Owner.entry(self, self.state, action, device, note, by)

    def post(self, entry: dict):
        r = self.client.post("/v1/devices", headers=self.auth, json={"entry": entry})
        if r.status_code == 200:
            self.state = devices.apply(self.user_id, self.public, devices.clean(entry), self.state)
            assert (r.json()["seq"], r.json()["head"]) == (self.state.seq, self.state.head)
        return r

    def put(self, action: str, device: Device, note: str = "", by=None):
        return self.post(self.make(action, device, note, by))


def test_the_relay_says_that_it_keeps_device_lists(client):
    alice = Person(client, "Alice")
    alice.register()
    nonce = client.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
    answer = client.post("/v1/login", json={"user_id": alice.user_id, "nonce": nonce,
                                            "signature": alice.sign(login_message(nonce))}).json()
    assert answer["devices"] is True


def test_an_id_writes_its_list_and_reads_it_back(client):
    alice, desk, phone = Holder(client, "Alice").join(requests=True), Device(), Device()
    empty = client.get("/v1/devices", headers=alice.auth).json()
    assert (empty["seq"], empty["head"], empty["main"], empty["entries"]) == (0, "", "", [])
    assert empty["user_id"] == alice.user_id and empty["public_key"] == alice.public_b64

    first = alice.put("main", desk)
    assert first.status_code == 200, first.text
    assert first.json()["main"] == desk.id and len(first.json()["entries"]) == 1
    assert alice.put("add", phone).status_code == 200

    whole = client.get("/v1/devices", headers=alice.auth).json()
    assert whole["seq"] == 2 and whole["main"] == desk.id and whole["skip"] == []
    # What the relay hands out is what was signed: it follows by the rules alone.
    state = devices.State()
    for entry in whole["entries"]:
        state = devices.apply(alice.user_id, alice.public, devices.clean(entry), state)
    assert (state.seq, state.head, state.linked) == (2, whole["head"], [phone.id])
    assert [e["seq"] for e in client.get("/v1/devices?since=1", headers=alice.auth).json()["entries"]] == [2]
    assert client.get("/v1/devices").status_code == 401


def test_the_relay_takes_no_entry_the_others_would_refuse(client):
    alice, mallory = Holder(client, "Alice").join(requests=True), Holder(client, "Mallory").join(requests=True)
    desk, phone, theirs = Device(), Device(), Device()
    assert alice.put("main", desk).status_code == 200
    assert mallory.put("main", Device()).status_code == 200

    # Somebody else's session: an entry goes into the list of whoever is
    # signed in, and Alice's signature does not hold there - not even on an
    # entry that would follow that list.
    r = mallory.post(Owner.entry(alice, mallory.state, "add", theirs))
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    r = mallory.post(Owner.entry(alice, mallory.state, "add", theirs, user_id=mallory.user_id))
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    # The right session, somebody else's signature.
    forged = alice.make("add", theirs, by=mallory)
    r = alice.post(forged)
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    # An entry that does not follow the last one: read the list, sign again.
    stale = {**alice.make("add", phone), "seq": 5}
    r = alice.post(stale)
    assert r.status_code == 409 and r.json()["error"] == "conflict"
    # The main device is not taken out.
    r = alice.put("remove", desk)
    assert r.status_code == 403 and r.json()["error"] == "forbidden"
    assert client.get("/v1/devices", headers=alice.auth).json()["seq"] == 1


def test_a_removed_device_stays_out_at_the_relay_too(client):
    alice, desk, phone = Holder(client, "Alice").join(requests=True), Device(), Device()
    assert alice.put("main", desk).status_code == 200
    assert alice.put("add", phone).status_code == 200
    assert alice.put("remove", phone, "erase").status_code == 200
    r = alice.put("add", phone)
    assert r.status_code == 403 and "stays out" in r.json()["error_description"]
    whole = client.get("/v1/devices", headers=alice.auth).json()
    assert whole["seq"] == 3 and [e["action"] for e in whole["entries"]] == ["main", "add", "remove"]


def test_an_id_has_only_so_many_linked_devices(client):
    alice, desk = Holder(client, "Alice").join(requests=True), Device()
    assert alice.put("main", desk).status_code == 200
    assert alice.put("add", Device()).status_code == 200
    gone = Device()
    assert alice.put("add", gone).status_code == 200
    r = alice.put("add", Device())
    assert r.status_code == 400 and r.json()["error"] == "too_many_devices"
    # One out, one in: what counts is who is on the list.
    assert alice.put("leave", gone, by=gone).status_code == 200
    assert alice.put("add", Device()).status_code == 200


def test_who_may_read_a_device_list(client):
    alice = Holder(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    carol = Person(client, "Carol").join(requests=True)
    desk, phone = Device(), Device()
    assert alice.put("main", desk).status_code == 200 and alice.put("add", phone).status_code == 200

    def read(person):
        return client.get(f"/v1/users/{alice.user_id}/devices", headers=person.auth)

    # A stranger: the main device and its certificate - enough to leave a few
    # words for it - and not how many devices there are.
    stranger = read(bob).json()
    assert set(stranger) == {"user_id", "public_key", "main"}
    assert stranger["main"] == {"device": desk.id, "key": desk.public_b64,
                                "cert": alice.sign(devices.cert_message(alice.user_id, desk.public_b64))}
    # Bob asks; until Alice accepts, he is a stranger still.
    assert bob.add(alice).status_code == 200
    assert "entries" not in read(bob).json()
    assert alice.add(bob).status_code == 200
    accepted = read(bob).json()
    assert accepted["seq"] == 2 and accepted["main"] == desk.id and len(accepted["entries"]) == 2
    assert [e["seq"] for e in client.get(f"/v1/users/{alice.user_id}/devices?since=1",
                                         headers=bob.auth).json()["entries"]] == [2]
    # Somebody Alice blocked reads no more than a stranger.
    assert client.put("/v1/blocks/" + bob.user_id, headers=alice.auth).status_code == 200
    assert "entries" not in read(bob).json()
    # A fellow member of a group, though no contact.
    assert "entries" not in read(carol).json()
    assert alice.add(carol).status_code == 200 and carol.add(alice).status_code == 200
    group = client.post("/v1/groups", headers=alice.auth, json={"title": "Team", "members": [carol.user_id]})
    assert group.status_code == 200, group.text
    assert client.delete("/v1/contacts/" + carol.user_id, headers=alice.auth).status_code == 200
    assert read(carol).json()["seq"] == 2
    # Nobody, and nobody's list.
    assert client.get(f"/v1/users/{alice.user_id}/devices").status_code == 401
    assert client.get("/v1/users/" + "0" * 32 + "/devices", headers=bob.auth).status_code == 404
    # Someone with no list yet.
    none = client.get(f"/v1/users/{bob.user_id}/devices", headers=carol.auth).json()
    assert none["main"] is None


def test_the_others_are_told_when_a_list_changes(client):
    alice, bob = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True)
    carol = Person(client, "Carol").join(requests=True)
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    with client.websocket_connect("/v1/ws", headers=bob.auth) as theirs, \
            client.websocket_connect("/v1/ws", headers=alice.auth) as own, \
            client.websocket_connect("/v1/ws", headers=carol.auth) as stranger:
        assert theirs.receive_json()["type"] == "hello"
        assert theirs.receive_json()["type"] == "presence"      # Alice came online
        assert own.receive_json()["type"] == "hello"
        assert stranger.receive_json()["type"] == "hello"
        assert alice.put("main", Device()).status_code == 200
        update = {"type": "devices.update", "user_id": alice.user_id, "seq": 1}
        assert theirs.receive_json() == update
        assert own.receive_json() == update
        # Nobody else: the next thing a stranger hears is its own ping answered.
        stranger.send_json({"type": "ping"})
        assert stranger.receive_json() == {"type": "pong"}


def test_a_list_is_kept_across_a_restart(tmp_path):
    path = str(tmp_path / "relay.sqlite3")
    desk, phone, laptop = Device(), Device(), Device()
    with TestClient(create_app(Settings(database=path))) as client:
        alice = Holder(client, "Alice").join(requests=True)
        for step in (("main", desk), ("add", phone), ("add", laptop), ("remove", phone)):
            assert alice.put(*step).status_code == 200
        before = alice.state
    store = Store(path)
    try:
        after = store.device_state(alice.user_id)
        assert after == before
        assert (after.main, after.linked, after.removed) == (desk.id, [laptop.id], [phone.id])
        assert store.device_state("0" * 32) == devices.State()
    finally:
        store.close()
