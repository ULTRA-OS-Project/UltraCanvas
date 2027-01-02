"""Somebody lost the telephone with the authenticator and every recovery
code: the team takes the second factor off the account - slowly, and never
one operator alone.

1. An operator who helps people (`people.help`) **asks** for it, from the
   conversation of the person who lost it: one of that very account, or one
   whose address was proved to be the account's (support.py).
2. **Another operator confirms** it. Not the same person with two roles, and
   not by two requests at the same moment: the row is locked, and it knows
   who asked.
3. The person is **told**: by mail, in every browser that is signed in to
   the account (templates/base.html), and as a conversation in UltraFeedback
   - a thief may have the mailbox as well.
4. For HOURS (72) anybody signed in to the account, or with the link of the
   mail, says ***That was not me***, and it is over. Signing in with the
   second factor says the same: who has it has not lost it.
5. Then it is off. **The password is still needed.**

Asked for again within a day of *That was not me*, the admins are mailed and
whoever confirms reads it. An operator's second factor is taken off by admins
only (`staff.manage`). The address of an account is never changed here: it
would hand the account to whoever convinces support.

It is carried out by the daily maintenance (`accounts maintain`), or at the
sign-in that comes first.
"""

from __future__ import annotations

import datetime as dt
import logging

from django.conf import settings
from django.core import signing
from django.core.mail import send_mail
from django.db import transaction
from django.template.loader import render_to_string
from django.urls import reverse
from django.utils import timezone

from ..identity import hosts
from . import two_factor
from .models import FactorRemoval, User

log = logging.getLogger(__name__)

HOURS = 72
KEEP_DAYS = 90                # how long one that is over is kept; the audit log says it for longer
SALT = "ultrastore-portal.factor-removal"
HELP, STAFF = "people.help", "staff.manage"


class Refused(Exception):
    """What the rules do not allow; the words are for the operator."""


def _audit(actor, action: str, user, **detail) -> None:
    from ..store.services import audit

    audit(actor, action, "account", str(user.pk), **detail)


def _may(actor, subject) -> None:
    if not actor.may(HELP):
        raise Refused(f"The role {actor.role} does not help with an account.")
    if subject.pk == actor.pk:
        raise Refused("Nobody takes off their own second factor here.")
    if subject.is_staff and not actor.may(STAFF):
        raise Refused("This is an operator's account: only an admin helps with it.")


def _open():
    return FactorRemoval.objects.filter(stopped_at__isnull=True, done_at__isnull=True)


def open_of(user) -> FactorRemoval | None:
    return _open().filter(user=user).first()


def to_confirm():
    """What waits for a second operator, the longest waiting first."""
    return _open().filter(confirmed_at__isnull=True).select_related("user", "started_by").order_by("started_at", "id")


def running():
    """Confirmed, and the person's to stop."""
    return _open().filter(confirmed_at__isnull=False).select_related("user", "started_by", "confirmed_by").order_by("due_at", "id")


def pending(user) -> FactorRemoval | None:
    """One the person has to know of: confirmed, and not carried out yet."""
    return _open().filter(user=user, confirmed_at__isnull=False).first()


# --------------------------------------------------------- two operators

@transaction.atomic
def start(subject, actor, *, conversation: int) -> FactorRemoval:
    subject = User.objects.select_for_update().get(pk=subject.pk)
    _may(actor, subject)
    if not two_factor.is_on(subject):
        raise Refused("This account has no second factor.")
    if open_of(subject) is not None:
        raise Refused("This is under way already.")
    lately = FactorRemoval.objects.filter(user=subject, stopped_by=FactorRemoval.PERSON, stopped_at__gt=timezone.now() - dt.timedelta(days=1)).exists()
    row = FactorRemoval.objects.create(user=subject, started_by=actor, conversation=conversation, again=lately)
    _audit(actor, "account.factor_removal_asked", subject, conversation=conversation, again=lately)
    if lately:
        _warn(row)
    return row


@transaction.atomic
def confirm(pk: int, actor) -> FactorRemoval:
    """The second operator. From now on the person has HOURS to stop it."""
    row = _open().select_for_update().filter(pk=pk).first()
    if row is None:
        raise Refused("This is over already.")
    _may(actor, row.user)
    if row.started_by_id is None or row.started_by_id == actor.pk:
        raise Refused("You asked for this: another operator confirms it.")
    if row.confirmed_at is not None:
        raise Refused("This is confirmed already.")
    if not two_factor.is_on(row.user):
        raise Refused("This account has no second factor any more.")
    now = timezone.now()
    row.confirmed_by, row.confirmed_at, row.due_at = actor, now, now + dt.timedelta(hours=HOURS)
    row.save(update_fields=["confirmed_by", "confirmed_at", "due_at"])
    _audit(actor, "account.factor_removal_confirmed", row.user, due=row.due_at.isoformat(timespec="minutes"))
    _tell(row, actor)
    return row


@transaction.atomic
def give_up(pk: int, actor, why: str) -> FactorRemoval:
    """The team stops it: whoever asked, or whoever looks at it second."""
    row = _open().select_for_update().filter(pk=pk).first()
    if row is None:
        raise Refused("This is over already.")
    _may(actor, row.user)
    why = " ".join(why.split())[:200]
    if not why:
        raise Refused("Say why: it stands in the audit log.")
    _stop(row, FactorRemoval.TEAM)
    _audit(actor, "account.factor_removal_stopped", row.user, by=FactorRemoval.TEAM, message=why)
    return row


# -------------------------------------------------------------- the person

def _stop(row: FactorRemoval, by: str) -> None:
    row.stopped_at, row.stopped_by = timezone.now(), by
    row.save(update_fields=["stopped_at", "stopped_by"])


@transaction.atomic
def not_me(user) -> bool:
    """*That was not me*, at any moment before it is carried out."""
    row = _open().select_for_update().filter(user=user).first()
    if row is None:
        return False
    _stop(row, FactorRemoval.PERSON)
    _audit(user, "account.factor_removal_stopped", user, by=FactorRemoval.PERSON)
    _note(row, "The account's owner says: that was not me. The second factor stays on.")
    return True


def has_it(user) -> None:
    """Somebody signed in with the second factor: it is not lost."""
    _not_needed(user, "The account was signed in to with the second factor: it is not lost, and stays on.")


def changed_by_them(user) -> None:
    """The person, signed in, turned the second factor off or set up a new
    one: there is nothing left to take off, and the new one is not it."""
    _not_needed(user, "The person changed two-factor sign-in on their own page: nothing is taken off any more.")


def _not_needed(user, note: str) -> None:
    for row in _open().filter(user=user):
        _stop(row, FactorRemoval.FACTOR)
        _audit(user, "account.factor_removal_stopped", user, by=FactorRemoval.FACTOR)
        _note(row, note)


def link(row: FactorRemoval) -> str:
    return hosts.account_url("factor_removal", signing.dumps({"r": row.pk}, salt=SALT))


def of_link(token: str) -> FactorRemoval | None:
    try:
        pk = int(signing.loads(token, salt=SALT, max_age=(HOURS + 24) * 3600)["r"])
    except (signing.BadSignature, KeyError, TypeError, ValueError):
        return None
    return _open().select_related("user").filter(pk=pk, confirmed_at__isnull=False).first()


# ------------------------------------------------------------- carried out

@transaction.atomic
def _carry_out(pk: int) -> bool:
    row = _open().select_for_update().filter(pk=pk, due_at__lte=timezone.now()).first()
    if row is None:
        return False
    factor = two_factor.of(row.user)
    if factor is None or factor.enabled_at is None or factor.enabled_at > row.started_at:   # not the one that was lost
        changed_by_them(row.user)
        return False
    two_factor.turn_off(row.user)
    row.done_at = timezone.now()
    row.save(update_fields=["done_at"])
    _audit(None, "account.factor_removed", row.user, asked_by=str(row.started_by or ""), confirmed_by=str(row.confirmed_by or ""))
    _note(row, "The second factor is off. The password is still needed.")
    _mail(row, "factor_removed.txt", "two-factor sign-in is off")
    return True


def carry_out_due(user=None) -> int:
    """Everything whose time is over, or only this account's."""
    due = _open().filter(due_at__lte=timezone.now())
    return sum(_carry_out(pk) for pk in list((due.filter(user=user) if user is not None else due).values_list("pk", flat=True)))


def maintain() -> int:
    """The daily maintenance: how many were carried out."""
    done = carry_out_due()
    over = timezone.now() - dt.timedelta(days=KEEP_DAYS)
    FactorRemoval.objects.filter(done_at__lt=over).delete()
    FactorRemoval.objects.filter(stopped_at__lt=over).delete()
    return done


# ------------------------------------------------------------ who is told

def _mail(row: FactorRemoval, template: str, subject: str) -> None:
    words = render_to_string("mail/" + template, {"user": row.user, "brand": hosts.brand(), "due": row.due_at, "hours": HOURS, "link": link(row) if row.done_at is None else "",
                                                  "signin": hosts.account_url("signin"), "two_factor": hosts.account_url("two_factor")})

    def send() -> None:
        try:
            send_mail(f"{hosts.brand()}: {subject}", words, None, [row.user.email])
        except Exception:   # noqa: BLE001 - the mail server, whatever it says; the browsers and UltraFeedback say it too
            log.exception("The mail about the second factor of account %s could not be sent", row.user_id)
    transaction.on_commit(send)


def _tell(row: FactorRemoval, actor) -> None:
    from ..feedback import conversations

    when = f"{timezone.localtime(row.due_at):%d %B %Y, %H:%M %Z}"
    conversations.begin_by_team(
        who={"id": str(actor.pk), "name": actor.shown_to_people or "ULTRA OS"}, author=row.user, about="account", mailed=False,
        title="Two-factor sign-in will be taken off your account",
        body=f"Somebody who says they are you has lost the telephone with the authenticator app, and the recovery codes. We take two-factor sign-in off this account on {when}.\n\n"
             f"If that was you, there is nothing to do. If it was not you, stop it here:\n{link(row)}\n\nWe never ask for your password or for a code.")
    _mail(row, "factor_removal.txt", "two-factor sign-in will be taken off your account")


def _note(row: FactorRemoval, words: str) -> None:
    """For the operators who are at it, in the conversation it came from."""
    from ..feedback import services as feedback
    from ..feedback.models import Entry, Item

    item = Item.objects.filter(pk=row.conversation).first()
    if item is not None:
        feedback.add_entry(item, kind=Entry.NOTE, author_name="The portal", staff=True, body=words)


def _warn(row: FactorRemoval) -> None:
    """The admins: somebody tries again what the person just stopped."""
    to = [user.email for user in User.objects.filter(is_staff=True, is_active=True) if user.may(STAFF)]
    words = (f"The second factor of account {row.user_id} is to be taken off again, asked for by {row.started_by}.\n\n"
             "Its owner stopped the same within the last day: \"That was not me\". Somebody may be trying to get into the account with our help. "
             f"Look at conversation {row.conversation} before anybody confirms it.\n\n{settings.BASE_URL}{reverse('operator:home')}\n")
    if to:
        transaction.on_commit(lambda: send_mail("UltraStore: a second factor is asked for again", words, None, to, fail_silently=True))
