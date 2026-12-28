"""Where a payee's money goes, and what happens when that changes.

A publisher is paid its share, an affiliate the commissions. Whoever gets
into the account of either wants that money sent somewhere else, so a change
of the place is, for both and here alone:

- **mailed** to the account's own address, which nobody can change from
  inside the account: what it was and what it is, all but the last four
  digits hidden, and what to do if it was somebody else;
- **waited on**: for PAYOUT_DETAILS_HOLD_DAYS (7) no payout is made to that
  payee, so its owner has the time to read the mail and put the details
  back - which is a change as well, and waits again. A payout made before
  the change keeps the details it was made with, and is paid;
- in the **audit log** (`publisher.paid_to`, `affiliate.paid_to`).

Payouts are made monthly. A run that finds a payee waiting writes its day
down (`payout_waits`), and the daily maintenance makes that payout up once
the days are over: a week does not become a month.

A payee is a row of a model that is a store.models.PaidTo.

Version: 0.30.0
"""

from __future__ import annotations

import datetime as dt
import logging

from django.core.mail import send_mail
from django.db import transaction
from django.template.loader import render_to_string
from django.utils import timezone

from ..identity import hosts
from ..identity.recovery import mask_email
from ..store.services import audit

log = logging.getLogger(__name__)

# The fields that say where the money goes, and what a person calls them.
FIELDS = {"payout_details": "bank details", "skrill_email": "Skrill address"}


@transaction.atomic
def save(payee, names: list[str], *, by, kind: str, target: str, people: list, whose: str, page: str):
    """Writes these fields of the payee and nothing else of the row. When
    they say another place for the money, `people` - the accounts that own it
    - are told: whose money it is, and the page the details are put back on."""
    before = type(payee).objects.select_for_update().get(pk=payee.pk)
    # Line ends and spaces differ between the page and the application, and pay nobody else.
    changed = [name for name in FIELDS if name in names and "".join(getattr(before, name).split()) != "".join(getattr(payee, name).split())]
    if changed:
        payee.paid_to_changed = timezone.now()
        names = [*names, "paid_to_changed"]
    payee.save(update_fields=names)
    if changed:
        audit(by, f"{kind}.paid_to", kind, target, changed=[FIELDS[name] for name in changed])
        rows = [{"what": FIELDS[name], "old": masked(name, getattr(before, name)), "new": masked(name, getattr(payee, name))} for name in changed]
        told = {"rows": rows, "whose": whose, "page": page, "when": payee.paid_to_changed, "payouts_from": payee.payouts_from}
        transaction.on_commit(lambda: _tell(people, told))
    return payee


def masked(name: str, value: str) -> str:
    """Enough to recognise an account by, not enough to use it: the last
    four digits, and the name beside them as it is."""
    if not value.strip():
        return "none"
    if name == "skrill_email":
        return mask_email(value)
    value, left = ", ".join(line.strip() for line in value.splitlines() if line.strip()), 4
    out = []
    for char in reversed(value):
        out.append("*" if char.isdigit() and left <= 0 else char)
        left -= char.isdigit()
    return "".join(reversed(out))


def _tell(people: list, told: dict) -> None:
    """The change is made by now: a mail that cannot go out does not undo it,
    and the audit log has it."""
    subject = f"UltraStore: your {' and '.join(row['what'] for row in told['rows'])} for payouts changed"
    for user in people:
        body = render_to_string("mail/paid_to_changed.txt", {**told, "user": user, "reset": hosts.account_url("password_reset")})
        try:
            send_mail(subject, body, None, [user.email])
        except Exception:   # noqa: BLE001 - the mail server, whatever it says
            log.exception("The mail about changed payout details could not be sent to account %s", user.pk)


def why(payee) -> str:
    """Why nothing is paid to this payee now, for the operator."""
    return (f"Where the money goes was changed on {timezone.localtime(payee.paid_to_changed):%Y-%m-%d}: "
            f"nothing is paid there before {payee.payouts_from}")


def leave_out(payee, until: dt.date) -> None:
    """A payout run for this day passed the payee over: made up later."""
    payee.payout_waits = max(payee.payout_waits or until, until)
    type(payee).objects.filter(pk=payee.pk).update(payout_waits=payee.payout_waits)


def waiting(model):
    """The payees a payout run passed over."""
    return model.objects.filter(payout_waits__isnull=False)


@transaction.atomic
def make_up(model, build) -> list:
    """The payouts of those whose days are over: `build(payee)` makes them."""
    made = []
    for payee in waiting(model):
        if payee.payouts_from is None:
            made += build(payee)
            model.objects.filter(pk=payee.pk).update(payout_waits=None)
    return made


def said(made: list, until: dt.date, model) -> str:
    """What a payout run tells the operator."""
    wait = waiting(model).count()
    if not made and not wait:
        return f"Nothing was due on {until}."
    return f"{len(made)} payout(s) made for what was due on {until}." + (
        f" {wait} payee(s) wait, because where their money goes was changed: see Waiting." if wait else "")
