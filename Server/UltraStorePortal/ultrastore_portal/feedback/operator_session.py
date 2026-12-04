"""An operator's signed session, as the marketplace service issues it
(Server/UltraStoreDb, ultrastore_db/operator_session.py - the format is
that file's, and a change there is a change here).

UltraFeedback Admin signs an operator in at the marketplace service, which
keeps the operator accounts, and sends that session here. A session is
`op1.<base64url payload>.<hmac-sha256 hex>`: the payload names the operator
(`id`, `name`, `role`) and when the session ends (`exp`, a Unix time); the
MAC is over the payload bytes with the secret both services are configured
with (ULTRASTORE_MARKET_OPERATOR_SESSION_SECRET there,
ULTRASTORE_PORTAL_FEEDBACK_OPERATOR_SESSION_SECRET here: the same value).
Without the secret no session is accepted, only the staff token.

The portal takes no package from the other services, so the few lines that
check a session are written out here.

Version: 0.1.0
"""

from __future__ import annotations

import base64
import hashlib
import hmac
import json
import time

PREFIX = "op1."
ROLES = ("admin", "reviewer", "support", "auditor")


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode().rstrip("=")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def issue(secret: str, *, operator_id: str, name: str, role: str, hours: int = 12, now: float | None = None) -> str:
    """A session as the marketplace service writes one: for the tests."""
    payload = json.dumps({"id": operator_id, "name": name, "role": role, "exp": int((now if now is not None else time.time()) + hours * 3600)},
                         separators=(",", ":"), sort_keys=True).encode()
    return PREFIX + _b64(payload) + "." + hmac.new(secret.encode(), payload, hashlib.sha256).hexdigest()


def verify(secret: str, token: str, now: float | None = None) -> dict | None:
    """The session's payload when the token is this secret's and not over,
    else None."""
    if not secret or not token.startswith(PREFIX):
        return None
    try:
        body_b64, mac = token[len(PREFIX):].split(".", 1)
        payload = _unb64(body_b64)
        if not hmac.compare_digest(hmac.new(secret.encode(), payload, hashlib.sha256).hexdigest().encode(), mac.encode()):
            return None
        data = json.loads(payload)
        if not isinstance(data, dict) or data.get("role") not in ROLES:
            return None
        if int(data.get("exp", 0)) < (now if now is not None else time.time()):
            return None
        return data
    except (ValueError, TypeError):
        return None
