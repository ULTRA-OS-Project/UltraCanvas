"""Whether a VAT id is valid, asked at VIES, the EU's own service: whether it
is valid, and - from most countries - whose it is.

What comes of it (`state`, kept in Organisation.vat_answer):

    valid      valid, and the name is the organisation's: that is a proof
    other      valid, and it is somebody else's name: shown, and proves nothing
    untold     valid, and the country does not say whose it is (Germany, Spain
               among them): an operator may confirm the name another way
    invalid    no such VAT id
    none       VIES did not answer: nothing changes, and it is asked again

VIES is out of reach for hours at a time, one country or all of it. So "none"
is a state like the others and refuses nobody.

With SELLER_VAT_ID set the question is asked in that name and VIES returns a
number for it (`reference`), which proves that it was asked, and when.

The answer's fields are read leniently (`valid` or `isValid`) and anything
that does not say so plainly is "none": this module was written without the
service in reach. `ultrastore-portal verify vat <VAT id>` shows what it says.

Version: 0.1.0
"""

from __future__ import annotations

import http.client
import json
import logging
import re
import urllib.error
import urllib.request

from django.conf import settings
from django.utils import timezone

from .. import constants, names
from ..models import Proof
from .base import Answer, Method, months_from

log = logging.getLogger(__name__)

VALID, OTHER, UNTOLD, INVALID, NONE = "valid", "other", "untold", "invalid", "none"
SECONDS = 10
MOST = 64 * 1024
# A VAT id's own country letters: Greece is EL, Northern Ireland XI.
COUNTRIES = {"AT", "BE", "BG", "CY", "CZ", "DE", "DK", "EE", "EL", "ES", "FI", "FR", "HR", "HU", "IE", "IT", "LT", "LU", "LV", "MT", "NL", "PL", "PT",
             "RO", "SE", "SI", "SK", "XI"}


def clean(value: str) -> str:
    """A VAT id as it is kept: capitals and digits, with its country."""
    value = re.sub(r"[^A-Z0-9+*]", "", (value or "").upper())
    if value.startswith("GR"):
        value = "EL" + value[2:]
    return value if value[:2] in COUNTRIES and 4 <= len(value) <= 14 else ""


def ask(vat_id: str) -> dict | None:
    """VIES's own answer; None when there was none."""
    question = {"countryCode": vat_id[:2], "vatNumber": vat_id[2:]}
    own = clean(settings.SELLER_VAT_ID)
    if own:
        question |= {"requesterMemberStateCode": own[:2], "requesterNumber": own[2:]}
    request = urllib.request.Request(settings.VERIFY_VIES_URL, data=json.dumps(question).encode(), method="POST",
                                     headers={"Content-Type": "application/json", "Accept": "application/json", "User-Agent": "UltraVerify"})
    try:
        with urllib.request.urlopen(request, timeout=SECONDS) as response:   # noqa: S310 - a fixed https address of the settings
            said = json.loads(response.read(MOST))
    except (OSError, http.client.HTTPException, ValueError) as error:   # an HTTPError is an OSError, bad JSON a ValueError
        log.warning("VIES did not answer: %s", error)
        return None
    return said if isinstance(said, dict) else None


def read(said: dict | None, organisation) -> dict:
    """What VIES said, as it is kept."""
    kept = {"state": NONE, "at": timezone.now().isoformat(timespec="seconds"), "vat_id": organisation.vat_id, "name": "", "reference": ""}
    valid = said.get("valid", said.get("isValid")) if said else None
    if not isinstance(valid, bool):
        if said:
            log.warning("VIES answered without saying whether the id is valid: %s", sorted(said))
        return kept
    if not valid:
        return {**kept, "state": INVALID}
    name = " ".join(str(said.get("name") or "").split())
    if not name.strip("-"):   # "---": the country does not say
        name = ""
    kept |= {"name": name[:200], "reference": str(said.get("requestIdentifier") or "")[:64]}
    if not name:
        return {**kept, "state": UNTOLD}
    return {**kept, "state": VALID if names.same(name, organisation.name) else OTHER}


TEXTS = {
    VALID: "The VAT id is valid and belongs to this name.",
    OTHER: "The VAT id is valid, and it belongs to another name. It proves nothing here.",
    UNTOLD: "The VAT id is valid. Its country does not say whose it is, so we look that up ourselves.",
    INVALID: "VIES knows no such VAT id.",
    NONE: "VIES, the EU's service for VAT ids, does not answer at the moment. We ask again; nothing is lost.",
}


class ViesMethod(Method):
    key, name, gives = "vies", "VIES, the EU's service for VAT ids", Proof.VAT

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        said = read(ask(organisation.vat_id), organisation)
        state = said["state"]
        return Answer(True if state == VALID else None if state == NONE else False, TEXTS[state], said,
                      until=months_from(timezone.localdate(), constants.VAT_MONTHS) if state == VALID else None)

    def again(self, organisation) -> Answer | None:
        return self.answer({}, organisation=organisation)
