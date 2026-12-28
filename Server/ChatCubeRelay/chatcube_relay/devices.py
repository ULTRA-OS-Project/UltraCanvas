"""The devices of a ChatCube ID, signed by the ID itself.

One ID can be used on several devices. Every device has a key of its own;
which devices belong to an ID is a log, as a group's member list is
(roster.py): each entry signed, and chained to the entry before by its hash.
The relay stores the log and hands it out, and a ChatCube follows it from the
first entry - so the relay cannot give an ID a device of its own making.

    main    this device is the main one: the installation that holds the
            ID's key. The first entry of every list; a later one replaces the
            main device, and the one it replaces is out
    add     this device belongs to the ID
    remove  the device is out (note "erase": it is asked to delete its
            history)
    leave   a device signs itself out

`main`, `add` and `remove` are signed with the ID's key, `leave` with the
key of the device that leaves. `main` and `add` carry a certificate as well:
the ID's signature over the device's key alone, which the device shows where
no list is in reach. A device that was taken out stays out: its key is never
listed again.

The rules here are the ones every client checks again
(Plugins/UltraIM/direct/DirectDevices.cpp); the relay checks them first so
that no entry gets into a list that the others would have to refuse."""

from __future__ import annotations

import base64
import hashlib
import re
from dataclasses import dataclass, field
from typing import Any

from .identity import decode_b64, verify

# More than anyone has: what the relay allows is its setting (max_devices).
MAX_DEVICES = 64
_DEVICE_ID = re.compile(r"[0-9a-f]{16}")
FIELDS = {"seq": int, "prev": str, "action": str, "device": str, "key": str, "at": int, "note": str,
          "cert": str, "sig": str}


class Refused(ValueError):
    """The entry does not hold; the message says why."""


class NotAllowed(Refused):
    """The entry is sound, but its signer may not do that."""


@dataclass
class State:
    seq: int = 0
    head: str = ""
    main: str = ""                                              # the main device's id
    devices: dict[str, str] = field(default_factory=dict)       # id -> public key (base64), as they came
    removed: list[str] = field(default_factory=list)            # ids that were taken out, or replaced

    @property
    def linked(self) -> list[str]:
        return [device for device in self.devices if device != self.main]


def device_id_for(public_key: bytes) -> str:
    """The first 16 hexadecimal digits of the SHA-256 of a device's key."""
    return hashlib.sha256(public_key).digest()[:8].hex()


def cert_message(user_id: str, key_b64: str) -> bytes:
    """What the ID signs of a device's key: the device's certificate."""
    return f"chatcube-device-cert-v1\n{user_id}\n{key_b64}".encode()


def statement(user_id: str, entry: dict[str, Any]) -> bytes:
    """What is signed."""
    return "\n".join(["chatcube-device-v1", user_id, str(entry["seq"]), entry["prev"], entry["action"],
                      entry["device"], entry["key"], str(entry["at"]), entry["note"]]).encode()


def entry_hash(user_id: str, entry: dict[str, Any]) -> str:
    """What the next entry names as `prev`."""
    signature = base64.b64encode(decode_b64(entry["sig"]) or b"")
    return hashlib.sha256(statement(user_id, entry) + b"\n" + signature).hexdigest()


def clean(entry: Any) -> dict[str, Any]:
    """The entry's own fields and no others."""
    if not isinstance(entry, dict):
        raise Refused("an entry is an object")
    out = {}
    for name, kind in FIELDS.items():
        value = entry.get(name)
        if type(value) is not kind or (kind is str and len(value) > 256) or (kind is int and not 0 <= value < 2 ** 53):
            raise Refused(f"the entry has no usable '{name}'")
        out[name] = value
    return out


def apply(user_id: str, id_key: bytes, entry: dict[str, Any], state: State) -> State:
    """The state after `entry`; Refused when it does not follow from the state
    before, its signature does not hold or its signer may not do that.
    `id_key` is the public key of the ID the list belongs to."""
    if entry["seq"] != state.seq + 1 or entry["prev"] != state.head:
        raise Refused("the entry does not follow the last one")
    action, device, note = entry["action"], entry["device"], entry["note"]
    if not _DEVICE_ID.fullmatch(device):
        raise Refused("the entry names no device")
    main, devices, removed = state.main, dict(state.devices), list(state.removed)
    signer = id_key
    if action in ("main", "add"):
        key = decode_b64(entry["key"])
        # One spelling of a key, so that everyone hashes the same statement.
        if not key or len(key) != 32 or base64.b64encode(key).decode() != entry["key"]:
            raise Refused("the entry has no usable key")
        if device_id_for(key) != device:
            raise Refused("the key is not the device's")
        if note:
            raise Refused("the entry says more than it may")
        if device in removed:
            raise NotAllowed("a device that was taken out stays out")
        certificate = decode_b64(entry["cert"])
        if not certificate or not verify(id_key, cert_message(user_id, entry["key"]), certificate):
            raise Refused("the certificate does not hold")
        if action == "main":
            if device == main:
                raise Refused("that is the main device already")
            if main:
                # Replaced: the device that was main is out.
                del devices[main]
                removed.append(main)
            devices.setdefault(device, entry["key"])
            main = device
        else:
            if entry["seq"] == 1:
                raise Refused("the list has no beginning")
            if device in devices:
                raise Refused("the device is on the list already")
            devices[device] = entry["key"]
            if len(devices) > MAX_DEVICES:
                raise Refused("the list is full")
    elif action in ("remove", "leave"):
        if entry["seq"] == 1:
            raise Refused("the list has no beginning")
        if entry["key"] or entry["cert"] or note not in (("", "erase") if action == "remove" else ("",)):
            raise Refused("the entry says more than it may")
        if device not in devices:
            raise Refused("the device is not on the list")
        if device == main:
            raise NotAllowed("the main device is replaced, not taken out")
        if action == "leave":
            signer = decode_b64(devices[device]) or b""
        del devices[device]
        removed.append(device)
    else:
        raise Refused("the entry says nothing known")
    signature = decode_b64(entry["sig"])
    if not signature or not verify(signer, statement(user_id, entry), signature):
        raise Refused("the signature does not hold")
    return State(entry["seq"], entry_hash(user_id, entry), main, devices, removed)
