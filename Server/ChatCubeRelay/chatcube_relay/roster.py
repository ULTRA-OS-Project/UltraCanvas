"""A group's member list, signed by the members themselves.

Every change to who is in a group is an entry in the group's log: signed by
whoever made it, and chained to the entry before by its hash. It is signed
with the ID's key - what the main device does - or, since 1.14, with the key
of the device that made it: such an entry names the device ("device") and
carries its key ("dkey") and the ID's certificate for that key ("cert"), so
that whoever reads the log knows the device was its actor's without asking
anybody. That the device is still on its ID's list when the entry is posted
is the relay's to check (app.py: it comes from that device, signed in); a
reader of the log cannot - the log has to hold for those who read it later. The relay stores the log and hands it out; a ChatCube follows it from
the first entry and seals its messages for the members it names, so the relay
cannot put anyone into a group on its own. The rules here are the ones every
client checks again (Plugins/UltraIM/direct/DirectRoster.cpp, where they are
described); the relay checks them first so that no entry gets into a log that
the members would have to refuse."""

from __future__ import annotations

import base64
import hashlib
import re
from dataclasses import dataclass, field
from typing import Any

from . import devices
from .identity import decode_b64, user_id_for, verify

MAX_MEMBERS = 5000
_USER_ID = re.compile(r"[0-9a-f]{32}")
_SIGNED_GROUP_ID = re.compile(r"s[0-9a-f]{39}")
FIELDS = {"seq": int, "prev": str, "action": str, "actor": str, "subject": str, "at": int, "note": str,
          "key": str, "sig": str}
# An entry signed by a device of its actor (1.14): all three, or none.
DEVICE_FIELDS = ("device", "dkey", "cert")


class Refused(ValueError):
    """The entry does not hold; the message says why."""


class NotAllowed(Refused):
    """The entry is sound, but its actor may not do that."""


@dataclass
class State:
    seq: int = 0
    head: str = ""
    owner: str = ""
    public: bool = False
    members: list[str] = field(default_factory=list)     # in the order they came


def signed_group_id(owner: str, nonce: str) -> str:
    return "s" + hashlib.sha256(f"chatcube-group-id-v1\n{owner}\n{nonce}".encode()).hexdigest()[:39]


def is_signed_group_id(group_id: str) -> bool:
    return _SIGNED_GROUP_ID.fullmatch(group_id) is not None


def statement(group_id: str, entry: dict[str, Any]) -> bytes:
    """What is signed: by the ID's key, or - naming the device - by a device's."""
    device = entry.get("device")
    parts = ["chatcube-group-v2" if device else "chatcube-group-v1", group_id, str(entry["seq"]), entry["prev"],
             entry["action"], entry["actor"], entry["subject"], str(entry["at"]), entry["note"]]
    return "\n".join(parts + ([device] if device else [])).encode()


def entry_hash(group_id: str, entry: dict[str, Any]) -> str:
    """What the next entry names as `prev`."""
    signature = base64.b64encode(decode_b64(entry["sig"]) or b"")
    return hashlib.sha256(statement(group_id, entry) + b"\n" + signature).hexdigest()


def clean(entry: Any) -> dict[str, Any]:
    """The entry's own fields and no others."""
    if not isinstance(entry, dict):
        raise Refused("an entry is an object")
    out = {}
    for name, kind in FIELDS.items():
        value = entry.get(name)
        if type(value) is not kind or (kind is str and len(value) > 40 * MAX_MEMBERS):
            raise Refused(f"the entry has no usable '{name}'")
        out[name] = value
    given = [name for name in DEVICE_FIELDS if name in entry]
    if given:
        for name in DEVICE_FIELDS:
            value = entry.get(name)
            if type(value) is not str or not value or len(value) > 200:
                raise Refused(f"the entry has no usable '{name}'")
            out[name] = value
    return out


def apply(group_id: str, entry: dict[str, Any], state: State) -> State:
    """The state after `entry`; Refused when it does not follow from the state
    before, its signature does not hold or its actor may not do that."""
    if entry["seq"] != state.seq + 1 or entry["prev"] != state.head:
        raise Refused("the entry does not follow the last one")
    actor, action, note = entry["actor"], entry["action"], entry["note"]
    subjects = entry["subject"].split(",")
    if len(subjects) > MAX_MEMBERS or not all(_USER_ID.fullmatch(s) for s in [actor, *subjects]):
        raise Refused("the entry names someone who is none")
    key, signature = decode_b64(entry["key"]), decode_b64(entry["sig"])
    if not key or not signature or user_id_for(key) != actor:
        raise Refused("the key is not its actor's")
    signer = key
    if entry.get("device"):
        # Signed by a device: its key is the one named, and the actor's own
        # key says that it is the actor's device.
        signer, cert = decode_b64(entry["dkey"]), decode_b64(entry["cert"])
        if (not signer or len(signer) != 32 or devices.device_id_for(signer) != entry["device"] or not cert
                or not verify(key, devices.cert_message(actor, base64.b64encode(signer).decode()), cert)):
            raise Refused("the device is not its actor's")
    who = subjects[0]
    owner, public, members = state.owner, state.public, list(state.members)
    if action in ("create", "adopt"):
        if entry["seq"] != 1:
            raise Refused("the group has a list already")
        if len(set(subjects)) != len(subjects):
            raise Refused("someone is named twice")
        members = subjects
        if action == "create":
            if not re.fullmatch(r"[0-9a-f]{32}", note) or signed_group_id(actor, note) != group_id or who != actor:
                raise Refused("the group is not its actor's")
            owner, public = actor, False
        else:
            if is_signed_group_id(group_id):
                raise Refused("the group cannot be adopted")
            if actor not in members:
                raise NotAllowed("only a member writes the list down")
            owner, _, opened = note.partition(":")
            if not _USER_ID.fullmatch(owner) or opened not in ("public", "private"):
                raise Refused("the note is not complete")
            public = opened == "public"
    else:
        if entry["seq"] == 1:
            raise Refused("the list has no beginning")
        if len(subjects) != 1 or note:
            raise Refused("the entry is about one person")
        member = actor in members
        owns = member and actor == owner
        if action == "add":
            if not member:
                raise NotAllowed("only a member adds someone")
            members += [who] if who not in members else []
        elif action == "join":
            if who != actor or not public:
                raise NotAllowed("the group is not open to join")
            members += [who] if who not in members else []
        elif action in ("remove", "leave"):
            allowed = (who == actor and member) if action == "leave" else (owns and who != actor)
            if not allowed:
                raise NotAllowed("only the owner takes someone out")
            members = [m for m in members if m != who]
        elif action in ("public", "private"):
            if not owns or who != actor:
                raise NotAllowed("only the owner opens or closes the group")
            public = action == "public"
        else:
            raise Refused("the entry says nothing known")
        if len(members) > MAX_MEMBERS:
            raise Refused("the group is full")
    if not verify(signer, statement(group_id, entry), signature):
        raise Refused("the signature does not hold")
    return State(entry["seq"], entry_hash(group_id, entry), owner, public, members)
