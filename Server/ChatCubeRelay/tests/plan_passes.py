"""What the store's portal is to the relay in the tests: a key, its JWKS
document, and the passes it signs (chatcube_relay/plans.py says what a pass
is). `with_plan` is the whole of it: this person's ID has a paid plan.

Run, it is the same portal for a relay started by somebody else - the C++
tests of ChatCube Direct (Tests/UltraIM/DirectTestSupport.h), whose relay gets
the keys in CHATCUBE_RELAY_PLAN_KEYS:

    python3 tests/plan_passes.py keys <key.pem>                  makes the key, prints its JWKS document
    python3 tests/plan_passes.py pass <key.pem> <chatcube id>    prints a pass that key signs for the ID
"""

from __future__ import annotations

import base64
import datetime
import hashlib
import json
import sys
import time

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa

ISSUER = "https://account.example.org"
KEY = rsa.generate_private_key(public_exponent=65537, key_size=2048)
KID = "test-key"


def b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def _uint(value: int) -> str:
    return b64(value.to_bytes((value.bit_length() + 7) // 8, "big"))


def jwks(key=KEY, kid: str = KID) -> str:
    numbers = key.public_key().public_numbers()
    return json.dumps({"keys": [{"kty": "RSA", "n": _uint(numbers.n), "e": _uint(numbers.e), "kid": kid,
                                 "use": "sig", "alg": "RS256"}]})


JWKS = jwks()
# What a relay that takes these passes is set up with.
PLANS = {"plan_issuer": ISSUER, "plan_keys": JWKS}


def day(days_from_now: int = 30) -> str:
    return (datetime.datetime.now(datetime.timezone.utc).date() + datetime.timedelta(days=days_from_now)).isoformat()


def account_of(user_id: str) -> str:
    """An account of this ID's own, as the portal would name it."""
    return b64(hashlib.sha256(("account of " + user_id).encode()).digest())


def sign(claims: dict, key=KEY, kid: str = KID, alg: str = "RS256") -> str:
    header = {"alg": alg, "typ": "JWT", "kid": kid}
    body = b64(json.dumps(header).encode()) + "." + b64(json.dumps(claims).encode())
    return body + "." + b64(key.sign(body.encode(), padding.PKCS1v15(), hashes.SHA256()))


def make_pass(user_id: str, account: str = "", paid_until: str = "", key=KEY, kid: str = KID, **claims) -> str:
    now = int(time.time())
    return sign({"iss": ISSUER, "aud": "chatcube-relay", "purpose": "chatcube_plan",
                 "sub": account or account_of(user_id), "chatcube_id": user_id,
                 "paid_until": paid_until or day(), "iat": now, "exp": now + 600, **claims}, key, kid)


def show(client, person, **how):
    """The person's ChatCube hands the relay a pass."""
    return client.put("/v1/profile/plan", headers=person.auth,
                      json={"plan_pass": make_pass(person.user_id, **how)})


def with_plan(client, person, **how):
    r = show(client, person, **how)
    assert r.status_code == 200 and r.json()["paid_plan"], r.text
    return person


def main(arguments: list[str]) -> int:
    if len(arguments) == 2 and arguments[0] == "keys":
        with open(arguments[1], "wb") as out:
            out.write(KEY.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
                                        serialization.NoEncryption()))
        print(JWKS)
        return 0
    if len(arguments) == 3 and arguments[0] == "pass":
        with open(arguments[1], "rb") as kept:
            key = serialization.load_pem_private_key(kept.read(), password=None)
        print(make_pass(arguments[2], key=key))
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
