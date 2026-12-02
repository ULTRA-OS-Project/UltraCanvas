"""Who a session token belongs to.

A person signs in once, with UltraAccount, and every application on the
machine carries that session's token (Apps/UltraAccount/core). This service
keeps no passwords and no sessions of its own: it asks the account whose
access token it was handed (GET <account>/oauth/userinfo, the token as the
bearer - OpenID Connect, Server/UltraStorePortal) and believes the answer
for a few minutes. What it keeps of a person is their account id
and the name they show.

`Verifier` is the call, so a test answers from a dict and nothing here
touches the network in a test.
"""

from __future__ import annotations

import hashlib
import json
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from typing import Callable


@dataclass
class Person:
    id: str
    name: str      # what others read beside their words; never the email
    email: str     # for the team only


class AccountError(Exception):
    """The account service refused the token (`status` 401 or 403, with its
    own error code) or could not be asked (`status` 503)."""

    def __init__(self, status: int, code: str, description: str) -> None:
        super().__init__(description)
        self.status, self.code, self.description = status, code, description


Verifier = Callable[[str], Person]


def shown_name(profile: dict) -> str:
    name = str(profile.get("name") or "").strip()
    return name[:80] if name else "User " + str(profile.get("sub", ""))[-4:].upper()


def account_service_verifier(account_url: str, timeout: float = 10.0) -> Verifier:
    def verify(token: str) -> Person:
        request = urllib.request.Request(account_url.rstrip("/") + "/oauth/userinfo", headers={"Authorization": "Bearer " + token, "Accept": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=timeout) as reply:
                profile = json.loads(reply.read().decode("utf-8"))
        except urllib.error.HTTPError as e:
            try:
                detail = json.loads(e.read().decode("utf-8"))
            except ValueError:
                detail = {}
            if e.code in (401, 403):
                raise AccountError(e.code, str(detail.get("error") or "signed_out"),
                                   str(detail.get("error_description") or "This machine is signed out: sign in with UltraAccount again")) from e
            raise AccountError(503, "account_unavailable", "The account service could not be asked: try again in a moment") from e
        except (OSError, ValueError) as e:
            raise AccountError(503, "account_unavailable", "The account service could not be asked: try again in a moment") from e
        if not isinstance(profile, dict) or not profile.get("sub"):
            raise AccountError(503, "account_unavailable", "The account service's answer could not be read")
        if not profile.get("email_verified", True):
            raise AccountError(403, "email_not_verified", "Verify your email address in UltraAccount first")
        return Person(id=str(profile["sub"]), name=shown_name(profile), email=str(profile.get("email") or ""))
    return verify


class CachedVerifier:
    """A verifier's answers kept for `seconds`, under the token's hash."""

    def __init__(self, verify: Verifier, seconds: int = 300, limit: int = 10000) -> None:
        self._verify, self._seconds, self._limit = verify, seconds, limit
        self._known: dict[str, tuple[float, Person]] = {}

    def __call__(self, token: str) -> Person:
        key = hashlib.sha256(token.encode()).hexdigest()
        now = time.monotonic()
        hit = self._known.get(key)
        if hit and hit[0] > now:
            return hit[1]
        person = self._verify(token)
        if len(self._known) >= self._limit:
            self._known = {k: v for k, v in self._known.items() if v[0] > now}
            if len(self._known) >= self._limit:
                self._known.clear()
        if self._seconds > 0:
            self._known[key] = (now + self._seconds, person)
        return person
