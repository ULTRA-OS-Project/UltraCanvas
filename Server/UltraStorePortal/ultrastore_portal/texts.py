"""A text message to a phone: the code that proves a number (verify/methods/phone.py;
with UltraVerify off an affiliate's, affiliates/services.py).

It goes through BudgetSMS (its "HTTP API Specification"): one GET with the
account (BUDGETSMS_USERNAME, _USERID, _HANDLE), the sender (BUDGETSMS_FROM),
the number and the text. The answer's text says how it went - "OK <id>" or
"ERR <code>" - not its HTTP status. Without the account nothing can be sent:
on a developer's machine and in the tests the text is kept in `outbox`, and
in production an affiliate's number is confirmed by the operator at the
review instead. Every text is the operator's money: `used_up` tells the
operator, once a day, that all of a day's went out (TEXTS_PER_DAY).

Version: 0.36.0 - the portal's, not the affiliate programme's alone: moved here; used_up
Version: 0.29.0 - BudgetSMS, in place of a gateway of the operator's own (TEXT_GATEWAY_URL)
Version: 0.10.0
"""

from __future__ import annotations

import datetime as dt
import http.client
import logging
import urllib.parse
import urllib.request

from django.conf import settings
from django.core.mail import send_mail
from django.utils import timezone

log = logging.getLogger(__name__)
outbox: list[tuple[str, str]] = []   # (number, text): what a developer's machine and the tests "sent"

BUDGETSMS_URL = "https://api.budgetsms.net/sendsms/"
# The errors the operator can do something about; the others are in chapter 11
# of the specification.
BUDGETSMS_ERRORS = {
    "1001": "the account has not enough credit",
    "1002": "wrong username, userid or handle",
    "1003": "the account is not active",
    "1004": "the account does not allow this server's IP address",
}


class TextError(Exception):
    """Its words are for the person who asked for the text; why it failed is in the log."""


def can_send() -> bool:
    return bool(settings.BUDGETSMS_HANDLE) or settings.DEBUG or settings.RUNNING_TESTS


def used_up(sent: int) -> None:
    """The day's texts are used up: the operator is told, once a day."""
    from .store.models import AuditEntry
    from .store.services import audit

    since = timezone.now() - dt.timedelta(days=1)
    if AuditEntry.objects.filter(action="affiliate.texts_paused", created__gt=since).exists():
        return
    audit(None, "affiliate.texts_paused", "affiliate", "texts", sent=sent, limit=settings.TEXTS_PER_DAY)
    log.error("No more texts for now: %d went out in the last 24 hours (ULTRASTORE_PORTAL_TEXTS_PER_DAY)", sent)
    if settings.TEXTS_ALERT_EMAIL:
        send_mail("UltraStore: no more text messages for now",
                  f"The store has sent {sent} text messages in the last 24 hours, which is all it may "
                  "(ULTRASTORE_PORTAL_TEXTS_PER_DAY). Until some of them are a day old it sends none: no "
                  "phone number is proven by a code.\n\nIf that many people really asked, raise the number. If "
                  "not, somebody is making the store send: the audit log has this entry, and the BudgetSMS account "
                  "the countries the numbers are in.", None, [settings.TEXTS_ALERT_EMAIL], fail_silently=True)


def send_text(number: str, text: str) -> None:
    if not settings.BUDGETSMS_HANDLE:
        if not (settings.DEBUG or settings.RUNNING_TESTS):
            raise TextError("The store cannot send text messages yet")
        outbox.append((number, text))
        log.info("Text to %s: %s", number, text)
        return
    shown = f"…{number[-2:]}"   # the log is not private
    query = urllib.parse.urlencode({
        "username": settings.BUDGETSMS_USERNAME, "userid": settings.BUDGETSMS_USERID, "handle": settings.BUDGETSMS_HANDLE,
        "from": settings.BUDGETSMS_FROM, "to": "".join(c for c in number if c.isdigit()), "msg": text})
    failed = TextError("The text could not be sent. Check the number, or try again later.")
    try:
        with urllib.request.urlopen(f"{BUDGETSMS_URL}?{query}", timeout=15) as response:   # noqa: S310 - a fixed https address
            answer = response.read(200).decode("utf-8", "replace").split()
    except (OSError, http.client.HTTPException) as error:
        log.warning("Text to %s not sent: %s", shown, error)
        raise failed from error
    result, detail = (answer + ["", ""])[:2]
    if result == "OK":
        # The id is what BudgetSMS asks for when a text did not arrive.
        log.info("Text to %s handed to BudgetSMS, id %s", shown, detail)
        return
    if result == "ERR":
        log.warning("Text to %s not sent: BudgetSMS error %s (%s)", shown, detail, BUDGETSMS_ERRORS.get(detail, "see its error codes"))
    else:
        log.warning("Text to %s not sent: BudgetSMS answered neither OK nor ERR", shown)
    raise failed
