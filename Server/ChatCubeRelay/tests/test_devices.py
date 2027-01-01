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
    """Someone signed in to the relay on their main device, who signs their
    device list: `devices` is the list as they follow it."""

    def put(self, action: str, device: Device, note: str = "", by=None, signed_in: bool = True):
        entry = self.device_entry(action, device.id, device.public_b64, note, by.sign if by else None)
        return self.post(entry, signed_in)

    def post(self, entry: dict, signed_in: bool = True):
        body = {"entry": entry} if signed_in else {"entry": entry, "user_id": self.user_id}
        r = self.client.post("/v1/devices", headers=self.auth if signed_in else {}, json=body)
        if r.status_code == 200:
            self.devices = devices.apply(self.user_id, self.public, devices.clean(entry), self.devices)
            assert (r.json()["seq"], r.json()["head"]) == (self.devices.seq, self.devices.head)
        return r

    @property
    def main(self) -> Device:
        """This person's own device, as a Device."""
        own = Device.__new__(Device)
        own.key, own.public, own.public_b64, own.id = self.device_key, self.device_public, self.device_b64, self.device_id
        return own


def signed_in(client: TestClient, user_id: str, device: Device) -> dict[str, str]:
    """The headers of `device` signed in as a device of `user_id`."""
    nonce = client.post("/v1/login/challenge", json={"user_id": user_id}).json()["nonce"]
    r = client.post("/v1/login", json={"user_id": user_id, "device": device.id, "nonce": nonce,
                                       "signature": device.sign(login_message(nonce, device.id))})
    assert r.status_code == 200, r.text
    return {"Authorization": "Bearer " + r.json()["token"]}


def test_a_list_begins_with_nobody_signed_in_and_only_begins_so(client):
    alice = Holder(client, "Alice")
    assert alice.register().status_code == 200
    # Nothing yet: nobody of Alice's could be signed in to write the first entry.
    bob = Person(client, "Bob").join(requests=True)
    assert not client.get(f"/v1/users/{alice.user_id}/devices", headers=bob.auth).json()["main"]
    # Not somebody else's first entry for her, and not for an ID nobody registered.
    mallory = Holder(client, "Mallory")
    forged = mallory.device_entry("main", mallory.device_id, mallory.device_b64)
    r = client.post("/v1/devices", json={"user_id": alice.user_id, "entry": forged})
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    assert client.post("/v1/devices", json={"user_id": mallory.user_id, "entry": forged}).status_code == 401
    assert client.post("/v1/devices", json={"entry": forged}).status_code == 401
    # Her own, signed with her ID's key.
    assert alice.put("main", alice.main, signed_in=False).status_code == 200
    alice.login(requests=True)
    whole = client.get("/v1/devices", headers=alice.auth).json()
    assert (whole["seq"], whole["main"], whole["skip"]) == (1, alice.device_id, [])
    assert whole["user_id"] == alice.user_id and whole["public_key"] == alice.public_b64
    # From then on the list is changed by a device of hers that is signed in:
    # the ID's signature alone - on a copied key, say - delivers nothing.
    phone = Device()
    assert alice.put("add", phone, signed_in=False).status_code == 401
    assert alice.put("main", phone, signed_in=False).status_code == 401
    assert alice.put("add", phone).status_code == 200
    assert client.get("/v1/devices").status_code == 401


def test_an_id_writes_its_list_and_reads_it_back(client):
    alice, phone, laptop = Holder(client, "Alice").join(requests=True), Device(), Device()
    assert alice.put("add", phone).status_code == 200
    whole = client.get("/v1/devices", headers=alice.auth).json()
    assert whole["seq"] == 2 and whole["main"] == alice.device_id
    # What the relay hands out is what was signed: it follows by the rules alone.
    state = devices.State()
    for entry in whole["entries"]:
        state = devices.apply(alice.user_id, alice.public, devices.clean(entry), state)
    assert (state.seq, state.head, state.linked) == (2, whole["head"], [phone.id])
    assert [e["seq"] for e in client.get("/v1/devices?since=1", headers=alice.auth).json()["entries"]] == [2]
    # A linked device reads the list too, and signs itself out of it - that
    # entry is its own to sign. Adding a device is not.
    as_phone = signed_in(client, alice.user_id, phone)
    assert client.get("/v1/devices", headers=as_phone).json()["seq"] == 2
    added = alice.device_entry("add", laptop.id, laptop.public_b64, sign=phone.sign)
    r = client.post("/v1/devices", headers=as_phone, json={"entry": added})
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    left = alice.device_entry("leave", phone.id, sign=phone.sign)
    assert client.post("/v1/devices", headers=as_phone, json={"entry": left}).status_code == 200
    assert client.get("/v1/devices", headers=alice.auth).json()["seq"] == 3


def test_the_relay_takes_no_entry_the_others_would_refuse(client):
    alice, mallory = Holder(client, "Alice").join(requests=True), Holder(client, "Mallory").join(requests=True)
    phone, theirs = Device(), Device()

    # Somebody else's session: an entry goes into the list of whoever is
    # signed in, and Alice's signature does not hold there - not even on an
    # entry that would follow that list.
    other = Holder.elsewhere(alice)
    other.devices = mallory.devices
    r = mallory.post(other.device_entry("add", theirs.id, theirs.public_b64))
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    # The right session, somebody else's signature.
    r = alice.put("add", theirs, by=mallory)
    assert r.status_code == 400 and r.json()["error"] == "invalid_entry"
    # An entry that does not follow the last one: read the list, sign again.
    stale = {**alice.device_entry("add", phone.id, phone.public_b64), "seq": 5}
    r = alice.post(stale)
    assert r.status_code == 409 and r.json()["error"] == "conflict"
    # The main device is not taken out.
    r = alice.put("remove", alice.main)
    assert r.status_code == 403 and r.json()["error"] == "forbidden"
    assert client.get("/v1/devices", headers=alice.auth).json()["seq"] == 1


def test_a_device_off_the_list_is_out_at_once(client):
    """Its sign-ins end, what waited for it and its keys for new sessions go,
    its connection closes - and it does not come back."""
    alice, bob, phone = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True), Device()
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)
    keys = {"id": "0" * 15 + "1", "created": 1, "x": base64.b64encode(bytes(32)).decode(),
            "k": base64.b64encode(bytes(1184)).decode()}
    keys["sig"] = phone.sign(b"chatcube-prekey-v1\n" + "\n".join(
        [user_id_for(phone.public), keys["id"], str(keys["created"]), keys["x"], keys["k"]]).encode())
    assert client.put("/v1/prekeys", headers=as_phone, json={"prekeys": keys}).status_code == 200
    copy = {"to": alice.user_id, "device": phone.id, "message_id": "m-1", "conversation": bob.user_id, "envelope": "E"}
    assert client.post("/v1/messages", headers=bob.auth, json={"messages": [copy]}).json()["accepted"][0]["id"]
    assert len(client.get("/v1/messages", headers=as_phone).json()["messages"]) == 1

    with client.websocket_connect("/v1/ws", headers=as_phone) as socket:
        assert socket.receive_json() == {"type": "hello", "user_id": alice.user_id, "device": phone.id,
                                         "waits_for_email": False}
        assert alice.put("remove", phone, "erase").status_code == 200
        with pytest.raises(Exception):          # closed by the relay
            for _ in range(5):
                socket.receive_json()
    assert client.get("/v1/messages", headers=as_phone).status_code == 401
    nonce = client.post("/v1/login/challenge", json={"user_id": alice.user_id}).json()["nonce"]
    r = client.post("/v1/login", json={"user_id": alice.user_id, "device": phone.id, "nonce": nonce,
                                       "signature": phone.sign(login_message(nonce, phone.id))})
    # It is told so, with the list that says it (it showed that it is that device).
    assert r.status_code == 403 and r.json()["error"] == "device_removed"
    assert r.json()["devices"]["seq"] == 3 and r.json()["devices"]["entries"][-1]["action"] == "remove"
    store = client.app.state.store
    assert store.prekeys([alice.user_id]) == {} and store.pending(alice.user_id, phone.id, False, 0) == []
    # Should keys of a device that is out be there all the same, nobody is handed them.
    store.set_prekeys(alice.user_id, phone.id, "{}")
    assert store.prekeys([alice.user_id]) == {}
    # A copy still sent for it is not kept, and the sender is told.
    r = client.post("/v1/messages", headers=bob.auth, json={"messages": [dict(copy, message_id="m-2")]}).json()
    assert r["accepted"] == [{"to": alice.user_id, "device": phone.id, "message_id": "m-2", "id": None, "gone": True}]
    assert r["devices"] == {alice.user_id: 3}
    # And it stays out.
    r = alice.put("add", phone)
    assert r.status_code == 403 and "stays out" in r.json()["error_description"]


def test_an_id_has_only_so_many_linked_devices(client):
    alice = Holder(client, "Alice").join(requests=True)
    assert alice.put("add", Device()).status_code == 200
    gone = Device()
    assert alice.put("add", gone).status_code == 200
    r = alice.put("add", Device())
    assert r.status_code == 400 and r.json()["error"] == "too_many_devices"
    # One out, one in: what counts is who is on the list.
    assert alice.put("leave", gone, by=gone).status_code == 200
    assert alice.put("add", Device()).status_code == 200


def test_a_copy_waits_for_one_device_and_no_other_takes_it(client):
    alice, bob, phone = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True), Device()
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)

    def copy(device: str, message_id: str = "m-1") -> dict:
        return {"to": alice.user_id, "device": device, "message_id": message_id, "conversation": bob.user_id,
                "envelope": "FOR-" + device}

    with client.websocket_connect("/v1/ws", headers=alice.auth) as main, \
            client.websocket_connect("/v1/ws", headers=as_phone) as other:
        assert main.receive_json()["device"] == alice.device_id and other.receive_json()["device"] == phone.id
        r = client.post("/v1/messages", headers=bob.auth,
                        json={"messages": [copy(alice.device_id), copy(phone.id)]}).json()
        ids = {a["device"]: a["id"] for a in r["accepted"]}
        assert len(ids) == 2 and all(ids.values()) and r["devices"] == {alice.user_id: 2}
        # Each device is pushed its own copy, of one message.
        assert main.receive_json()["message"]["envelope"] == "FOR-" + alice.device_id
        assert other.receive_json()["message"]["envelope"] == "FOR-" + phone.id
    # And asked for, each gets its own.
    assert [m["envelope"] for m in client.get("/v1/messages", headers=alice.auth).json()["messages"]] == \
        ["FOR-" + alice.device_id]
    assert [m["id"] for m in client.get("/v1/messages", headers=as_phone).json()["messages"]] == [ids[phone.id]]
    # One device's acknowledgement deletes its copy - never the other's.
    assert client.post("/v1/messages/ack", headers=alice.auth, json={"ids": list(ids.values())}).json()["deleted"] == 1
    assert client.get("/v1/messages", headers=alice.auth).json()["messages"] == []
    assert len(client.get("/v1/messages", headers=as_phone).json()["messages"]) == 1
    # The same message once more: only for the device that no longer has it.
    r = client.post("/v1/messages", headers=bob.auth,
                    json={"messages": [copy(alice.device_id), copy(phone.id)]}).json()
    assert [a["id"] is None for a in r["accepted"]] == [False, True]
    # A copy has to name its device.
    r = client.post("/v1/messages", headers=bob.auth, json={"messages": [
        {"to": alice.user_id, "message_id": "m-3", "conversation": bob.user_id, "envelope": "E"}]})
    assert r.status_code == 422


def test_what_waited_before_devices_is_the_main_devices(client):
    alice, bob, phone = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True), Device()
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)
    client.app.state.store._db.execute(
        "INSERT INTO messages(recipient, device, sender, message_id, conversation, envelope, created_at) "
        "VALUES (?,'',?,'old','dm','FROM-BEFORE',1)", (alice.user_id, bob.user_id))
    assert client.get("/v1/messages", headers=as_phone).json()["messages"] == []
    mine = client.get("/v1/messages", headers=alice.auth).json()["messages"]
    assert [m["envelope"] for m in mine] == ["FROM-BEFORE"]
    assert client.post("/v1/messages/ack", headers=as_phone, json={"ids": [mine[0]["id"]]}).json()["deleted"] == 0
    assert client.post("/v1/messages/ack", headers=alice.auth, json={"ids": [mine[0]["id"]]}).json()["deleted"] == 1


def test_keys_for_new_sessions_are_a_devices(client):
    alice, bob, carol = Holder(client, "Alice").join(requests=True), Person(client, "Bob").join(requests=True), \
        Person(client, "Carol").join(requests=True)
    phone = Device()
    assert alice.put("add", phone).status_code == 200
    as_phone = signed_in(client, alice.user_id, phone)

    def keys_of(device: Device, number: int) -> dict:
        keys = {"id": f"{number:016x}", "created": number, "x": base64.b64encode(bytes([number]) * 32).decode(),
                "k": base64.b64encode(bytes([number]) * 1184).decode()}
        keys["sig"] = device.sign(b"chatcube-prekey-v1\n" + "\n".join(
            [user_id_for(device.public), keys["id"], str(keys["created"]), keys["x"], keys["k"]]).encode())
        return keys

    mains, phones = keys_of(alice.main, 1), keys_of(phone, 2)
    assert client.put("/v1/prekeys", headers=alice.auth, json={"prekeys": mains}).status_code == 200
    assert client.put("/v1/prekeys", headers=as_phone, json={"prekeys": phones}).status_code == 200
    # One device's keys are not taken from another: each signs its own.
    assert client.put("/v1/prekeys", headers=alice.auth, json={"prekeys": phones}).status_code == 400
    assert client.put("/v1/prekeys", headers=as_phone, json={"prekeys": mains}).status_code == 400

    def ask(person) -> dict:
        return client.post("/v1/prekeys/query", headers=person.auth, json={"ids": [alice.user_id]}).json()["prekeys"]

    # Whom Alice let in gets every device's; a stranger the main device's alone.
    assert ask(bob) == {alice.user_id: {alice.device_id: mains}}
    assert alice.add(bob).status_code == 200 and bob.add(alice).status_code == 200
    assert ask(bob) == {alice.user_id: {alice.device_id: mains, phone.id: phones}}
    assert ask(carol) == {alice.user_id: {alice.device_id: mains}}


def test_who_may_read_a_device_list(client):
    alice = Holder(client, "Alice").join(requests=True)
    bob = Person(client, "Bob").join(requests=True)
    carol = Person(client, "Carol").join(requests=True)
    phone = Device()
    assert alice.put("add", phone).status_code == 200

    def read(person):
        return client.get(f"/v1/users/{alice.user_id}/devices", headers=person.auth)

    # A stranger: the main device and its certificate - enough to leave a few
    # words for it - and not how many devices there are.
    stranger = read(bob).json()
    assert set(stranger) == {"user_id", "public_key", "main"}
    assert stranger["main"] == {"device": alice.device_id, "key": alice.device_b64,
                                "cert": alice.sign(devices.cert_message(alice.user_id, alice.device_b64))}
    # Bob asks; until Alice accepts, he is a stranger still.
    assert bob.add(alice).status_code == 200
    assert "entries" not in read(bob).json()
    assert alice.add(bob).status_code == 200
    accepted = read(bob).json()
    assert accepted["seq"] == 2 and accepted["main"] == alice.device_id and len(accepted["entries"]) == 2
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
        assert alice.put("add", Device()).status_code == 200
        update = {"type": "devices.update", "user_id": alice.user_id, "seq": 2, "skip": []}
        assert theirs.receive_json() == update
        assert own.receive_json() == update
        # Nobody else: the next thing a stranger hears is its own ping answered.
        stranger.send_json({"type": "ping"})
        assert stranger.receive_json() == {"type": "pong"}


def test_a_list_is_kept_across_a_restart(tmp_path):
    path = str(tmp_path / "relay.sqlite3")
    phone, laptop = Device(), Device()
    with TestClient(create_app(Settings(database=path))) as client:
        alice = Holder(client, "Alice").join(requests=True)
        for step in (("add", phone), ("add", laptop), ("remove", phone)):
            assert alice.put(*step).status_code == 200
        before = alice.devices
    store = Store(path)
    try:
        after = store.device_state(alice.user_id)
        assert after == before
        assert (after.main, after.linked, after.removed) == (alice.device_id, [laptop.id], [phone.id])
        assert store.device_state("0" * 32) == devices.State()
    finally:
        store.close()
