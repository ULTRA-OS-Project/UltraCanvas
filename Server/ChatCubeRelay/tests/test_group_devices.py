"""A group's entry signed by a device of its actor (1.14): a linked device
makes a group and changes who is in it. The entry names the device and
carries its key and the ID's certificate for it; the relay takes it from
that device alone, signed in - a device the ID's list took out is not."""

from __future__ import annotations

import pytest
from fastapi.testclient import TestClient

from chatcube_relay import devices, roster
from chatcube_relay.app import create_app
from chatcube_relay.config import Settings
from chatcube_relay.identity import user_id_for

from test_devices import Device, Holder, signed_in
from test_relay import Person, signed_group, state_of


@pytest.fixture
def client(tmp_path):
    with TestClient(create_app(Settings(database=str(tmp_path / "relay.sqlite3")))) as c:
        yield c


def cert_of(owner: Person, device: Device) -> str:
    """The ID's word that the device is one of its own."""
    return owner.sign(devices.cert_message(owner.user_id, device.public_b64))


def by_device(owner: Person, device: Device, group_id: str, state: roster.State, action: str,
              subject: str = "", note: str = "", cert: str | None = None, sign=None, named: str | None = None) -> dict:
    """An entry `device` signs into a group's log for its owner."""
    e = {"seq": state.seq + 1, "prev": state.head, "action": action, "actor": owner.user_id,
         "subject": subject or owner.user_id, "at": 1_700_000_000_000, "note": note, "key": owner.public_b64,
         "device": named or device.id, "dkey": device.public_b64,
         "cert": cert_of(owner, device) if cert is None else cert}
    return {**e, "sig": (sign or device.sign)(roster.statement(group_id, e))}


def with_phone(client) -> tuple[Holder, Device, dict[str, str]]:
    alice, phone = Holder(client, "Alice").join(requests=True), Device()
    assert alice.put("add", phone).status_code == 200
    return alice, phone, signed_in(client, alice.user_id, phone)


def befriend(a: Person, b: Person) -> None:
    assert a.add(b).status_code == 200 and b.add(a).status_code == 200


def test_the_relay_says_that_it_takes_entries_signed_by_a_device(client):
    alice = Person(client, "Alice").join()
    r = alice.try_login()
    assert r.status_code == 200 and r.json()["device_entries"] is True


def test_what_a_device_signs_is_not_what_the_id_signs():
    device = Device()
    e = {"seq": 1, "prev": "", "action": "create", "actor": "a" * 32, "subject": "a" * 32, "at": 1, "note": "n",
         "key": "k"}
    plain = roster.statement("g", e)
    named = roster.statement("g", {**e, "device": device.id})
    assert plain.startswith(b"chatcube-group-v1\n") and named.startswith(b"chatcube-group-v2\n")
    assert named.endswith(b"\n" + device.id.encode()) and plain != named
    # The fields of a device come together, or not at all.
    whole = {**e, "sig": "s", "device": device.id, "dkey": device.public_b64, "cert": "c"}
    assert roster.clean(whole)["device"] == device.id
    assert "device" not in roster.clean({**e, "sig": "s"})
    for missing in roster.DEVICE_FIELDS:
        with pytest.raises(roster.Refused):
            roster.clean({k: v for k, v in whole.items() if k != missing})
        with pytest.raises(roster.Refused):
            roster.clean({**whole, missing: ""})


def test_a_linked_device_makes_a_group_and_changes_it(client):
    alice, phone, phone_auth = with_phone(client)
    bob, carol = Person(client, "Bob").join(), Person(client, "Carol").join()
    befriend(alice, bob)
    befriend(alice, carol)
    # Made on the phone: the group's first entry is the phone's.
    nonce = "cd" * 16
    gid = roster.signed_group_id(alice.user_id, nonce)
    members = ",".join([alice.user_id, bob.user_id])
    r = client.post("/v1/groups", headers=phone_auth, json={
        "title": "Team", "members": [bob.user_id], "group_id": gid,
        "entry": by_device(alice, phone, gid, roster.State(), "create", members, nonce)})
    assert r.status_code == 200, r.text
    assert r.json()["log_seq"] == 1 and r.json()["log"][0]["device"] == phone.id
    # Everybody who reads the log follows it by the same rules - Bob too.
    assert state_of(client, bob, gid).members == [alice.user_id, bob.user_id]

    def post(headers, entry):
        return client.post("/v1/groups/%s/log" % gid, headers=headers, json={"entry": entry})

    # The phone adds Carol; the main device, with the ID's key, takes Bob out;
    # the phone opens the group. One log, both kinds of entry.
    assert post(phone_auth, by_device(alice, phone, gid, state_of(client, alice, gid), "add", carol.user_id)).status_code == 200
    assert post(alice.auth, alice.entry(gid, state_of(client, alice, gid), "remove", bob.user_id)).status_code == 200
    assert post(phone_auth, by_device(alice, phone, gid, state_of(client, alice, gid), "public")).status_code == 200
    state = state_of(client, carol, gid)
    assert state.members == [alice.user_id, carol.user_id] and state.public and state.seq == 4
    assert [e.get("device", "") for e in client.get("/v1/groups/%s/log" % gid, headers=carol.auth).json()["entries"]] == [
        phone.id, phone.id, "", phone.id]


def test_an_entry_a_device_signed_comes_from_that_device(client):
    alice, phone, phone_auth = with_phone(client)
    bob = Person(client, "Bob").join()
    befriend(alice, bob)
    gid = signed_group(client, alice, bob)["group_id"]
    laptop = Device()
    assert alice.put("add", laptop).status_code == 200
    laptop_auth = signed_in(client, alice.user_id, laptop)

    def post(headers, entry):
        return client.post("/v1/groups/%s/log" % gid, headers=headers, json={"entry": entry})

    state = state_of(client, alice, gid)
    good = by_device(alice, phone, gid, state, "public")
    # Posted by another device of hers, or by her main one: not the phone's to post.
    assert post(laptop_auth, good).status_code == 403
    assert post(alice.auth, good).status_code == 403
    # Bob cannot post it either: it is hers.
    assert post(bob.auth, good).status_code == 403
    assert state_of(client, alice, gid).seq == state.seq
    # From the phone it is taken.
    assert post(phone_auth, good).status_code == 200


def test_a_device_that_is_not_its_actors_signs_nothing(client):
    alice, phone, phone_auth = with_phone(client)
    bob = Person(client, "Bob").join()
    befriend(alice, bob)
    gid = signed_group(client, alice, bob)["group_id"]
    state = state_of(client, alice, gid)

    def refused(entry) -> bool:
        r = client.post("/v1/groups/%s/log" % gid, headers=phone_auth, json={"entry": entry})
        return r.status_code == 400 and r.json()["error"] == "invalid_entry" and state_of(client, alice, gid).seq == state.seq

    other = Device()
    # A certificate that is another ID's word, not hers.
    assert refused(by_device(alice, phone, gid, state, "public", cert=bob.sign(devices.cert_message(bob.user_id, phone.public_b64))))
    # A certificate for another key than the one that signs.
    assert refused(by_device(alice, phone, gid, state, "public", cert=cert_of(alice, other)))
    # The right certificate, signed with another key.
    assert refused(by_device(alice, phone, gid, state, "public", sign=other.sign))
    # ... or with the ID's key over the device's statement: a device's entry is the device's.
    assert refused(by_device(alice, phone, gid, state, "public", sign=alice.sign))
    # No certificate at all.
    assert refused(by_device(alice, phone, gid, state, "public", cert="AAAA"))
    # What is signed names the device: said to be another's afterwards, it does not hold.
    moved = by_device(alice, phone, gid, state, "public")
    r = client.post("/v1/groups/%s/log" % gid, headers=phone_auth, json={"entry": {**moved, "device": other.id}})
    assert r.status_code == 403        # not the device that posts it
    # And the fields taken away: what is left is no entry of the ID's.
    bare = {k: v for k, v in moved.items() if k not in roster.DEVICE_FIELDS}
    assert refused(bare)


def test_a_device_named_by_another_key_is_not_that_device():
    owner_key = Device()            # an ID's key, for this check
    device, other = Device(), Device()
    user = user_id_for(owner_key.public)
    nonce = "ef" * 16
    gid = roster.signed_group_id(user, nonce)
    e = {"seq": 1, "prev": "", "action": "create", "actor": user, "subject": user, "at": 1, "note": nonce,
         "key": owner_key.public_b64, "device": other.id, "dkey": device.public_b64,
         "cert": owner_key.sign(devices.cert_message(user, device.public_b64))}
    signed = {**e, "sig": device.sign(roster.statement(gid, e))}
    with pytest.raises(roster.Refused):
        roster.apply(gid, roster.clean(signed), roster.State())
    # Named as it is, it holds.
    e["device"] = device.id
    signed = {**e, "sig": device.sign(roster.statement(gid, e))}
    assert roster.apply(gid, roster.clean(signed), roster.State()).members == [user]


def test_a_device_off_the_list_posts_nothing_though_its_certificate_holds(client):
    alice, phone, phone_auth = with_phone(client)
    bob = Person(client, "Bob").join()
    befriend(alice, bob)
    gid = signed_group(client, alice, bob)["group_id"]
    state = state_of(client, alice, gid)
    entry = by_device(alice, phone, gid, state, "public")
    # Taken off her list: its sign-in is over, and it gets no other.
    assert alice.put("remove", phone).status_code == 200
    assert client.post("/v1/groups/%s/log" % gid, headers=phone_auth, json={"entry": entry}).status_code == 401
    # Nobody else posts it for the device - not her main device either.
    assert client.post("/v1/groups/%s/log" % gid, headers=alice.auth, json={"entry": entry}).status_code == 403
    assert state_of(client, alice, gid).seq == state.seq
    # What it signed while it was hers stays in the log, and holds.
    alice2, phone2 = Holder(client, "Alma").join(requests=True), Device()
    assert alice2.put("add", phone2).status_code == 200
    phone2_auth = signed_in(client, alice2.user_id, phone2)
    nonce2 = "12" * 16
    gid2 = roster.signed_group_id(alice2.user_id, nonce2)
    r = client.post("/v1/groups", headers=phone2_auth, json={
        "title": "Kept", "members": [], "group_id": gid2,
        "entry": by_device(alice2, phone2, gid2, roster.State(), "create", alice2.user_id, nonce2)})
    assert r.status_code == 200, r.text
    assert alice2.put("remove", phone2).status_code == 200
    assert state_of(client, alice2, gid2).members == [alice2.user_id]
