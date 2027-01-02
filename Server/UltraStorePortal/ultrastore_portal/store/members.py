"""A publisher's people: who works for it, in which role, and how somebody
joins. The console's People page (web/members.py) is the side a person sees.

- **An owner says who.** Inviting, changing a role, taking somebody off:
  an owner's, and written to the audit log each time.
- **Somebody is invited, never added.** The mail goes to the address;
  whoever opens its link signed in with that address's account, and says
  yes, becomes a member with the invitation's role. Nobody is made one
  without knowing it, and an invitation is good for a week and once.
- **An invitation is worth what its sender may say today**: one sent by
  somebody who is no owner any more, or for a publisher the store has not
  accepted (or has suspended since), opens nothing. An advertiser without
  a shop has people like any publisher: Marketing and Billing are theirs
  most of all.
- **One publisher per account.** A person who works for one already does
  not join a second with the same account.
- **Nobody changes their own role, and nobody takes themselves off.** So
  one owner always stays: only owners act, and the one acting remains.
  Two owners who take the role from each other at the same moment are
  decided one after the other.
"""

from __future__ import annotations

from django.core import signing
from django.core.mail import send_mail
from django.db import transaction
from django.template.loader import render_to_string
from django.utils import timezone

from ..accounts import addresses
from ..identity import hosts
from .models import Publisher, PublisherInvitation, PublisherMember
from .services import audit

INVITATION_SALT = "ultrastore-portal.publisher-invitation"
ROLE_NAMES = dict(PublisherMember.ROLES)
ABOUT = {
    PublisherMember.OWNER: "Everything, these people included.",
    PublisherMember.DEVELOPER: "The apps, their listings and releases. Reads advertising.",
    PublisherMember.MARKETING: "Runs the advertising campaigns and reads their reports.",
    PublisherMember.BILLING: "Pays into the advertising balance. Reads advertising.",
    PublisherMember.ANALYST: "Reads advertising and its reports, and changes nothing.",
}


class Refused(Exception):
    """What the rules do not allow; the words are for the person."""


def open_to_people(publisher: Publisher) -> bool:
    """Whether people join it: once the store accepted it - as a publisher
    or as an advertiser without a shop - and while it is not suspended."""
    return publisher.state == Publisher.APPROVED


def _owner(publisher: Publisher, actor) -> PublisherMember:
    row = PublisherMember.objects.filter(publisher=publisher, user=actor, role=PublisherMember.OWNER).first()
    if row is None:
        raise Refused("Who works for a publisher is its owner's to say.")
    return row


def _role(role: str) -> str:
    if role not in ROLE_NAMES:
        raise Refused("There is no such role.")
    return role


def members(publisher: Publisher) -> list[PublisherMember]:
    return list(PublisherMember.objects.filter(publisher=publisher).select_related("user").order_by("created", "id"))


# ------------------------------------------------------------ an invitation

@transaction.atomic
def invite(publisher: Publisher, email: str, role: str, actor) -> PublisherInvitation:
    _owner(publisher, actor)
    if not open_to_people(publisher):
        raise Refused("People join a publisher once the store has accepted it.")
    email, role = (email or "").strip().lower(), _role(role)
    if "@" not in email or len(email) > 254 or "\0" in email:
        raise Refused("That is not an email address.")
    subject = addresses.account_of(email)
    if subject is not None and PublisherMember.objects.filter(publisher=publisher, user=subject).exists():
        raise Refused("This person works for the publisher already: change their role below.")
    PublisherInvitation.objects.filter(publisher=publisher, email=email, accepted__isnull=True, withdrawn__isnull=True).update(withdrawn=timezone.now())
    row = PublisherInvitation.objects.create(publisher=publisher, email=email, role=role, invited_by=actor)
    link = hosts.store_address("console:join", signing.dumps({"i": row.pk}, salt=INVITATION_SALT))
    words = render_to_string("mail/publisher_invitation.txt", {
        "by": actor.display_name, "publisher": publisher.name, "role": ROLE_NAMES[role], "about": ABOUT[role], "link": link,
        "days": PublisherInvitation.DAYS, "account": subject is not None, "signup": hosts.account_url("signup")})
    transaction.on_commit(lambda: send_mail(f"UltraStore: work with {publisher.name}", words, None, [email]))
    audit(actor, "publisher.invite", "publisher", publisher.slug, invitation=row.pk, role=role)   # the address is the invitation's, and goes with it
    return row


def _stands(row: PublisherInvitation) -> bool:
    return (row.invited_by_id is not None and open_to_people(row.publisher)
            and PublisherMember.objects.filter(publisher_id=row.publisher_id, user_id=row.invited_by_id, role=PublisherMember.OWNER).exists())


def waiting(publisher: Publisher) -> list[PublisherInvitation]:
    rows = PublisherInvitation.objects.filter(publisher=publisher, accepted__isnull=True, withdrawn__isnull=True).select_related("invited_by", "publisher")
    return [row for row in rows if row.good and _stands(row)]


@transaction.atomic
def withdraw(publisher: Publisher, pk, actor) -> None:
    _owner(publisher, actor)
    row = PublisherInvitation.objects.select_for_update().filter(pk=pk, publisher=publisher, accepted__isnull=True, withdrawn__isnull=True).first()
    if row is None:
        raise Refused("There is no such invitation any more.")
    row.withdrawn = timezone.now()
    row.save(update_fields=["withdrawn"])
    audit(actor, "publisher.invitation.withdraw", "publisher", publisher.slug, invitation=row.pk)


def invitation_of(token: str) -> PublisherInvitation | None:
    """The invitation a mailed link names, while it is good."""
    try:
        pk = int(signing.loads(token, salt=INVITATION_SALT, max_age=PublisherInvitation.DAYS * 24 * 3600)["i"])
    except (signing.BadSignature, KeyError, TypeError, ValueError):
        return None
    row = PublisherInvitation.objects.select_related("invited_by", "publisher").filter(pk=pk).first()
    return row if row is not None and row.good and _stands(row) else None


@transaction.atomic
def accept(invitation: PublisherInvitation, user) -> PublisherMember:
    """The person the invitation went to, signed in with that address."""
    row = PublisherInvitation.objects.select_for_update().select_related("publisher").get(pk=invitation.pk)
    if not row.good or not _stands(row):
        raise Refused("This invitation is not good any more. Ask for another one.")
    if not addresses.same(user.email, row.email) or not user.email_verified:
        raise Refused(f"The invitation went to {row.email}. Sign in with that account.")
    already = PublisherMember.objects.filter(user=user).select_related("publisher").first()
    if already is not None:
        if already.publisher_id == row.publisher_id:
            raise Refused(f"You work for {row.publisher.name} already.")
        raise Refused(f"This account works for {already.publisher.name}. An account belongs to one publisher: join with another account.")
    member = PublisherMember.objects.create(publisher=row.publisher, user=user, role=row.role)
    row.accepted = timezone.now()
    row.save(update_fields=["accepted"])
    audit(user, "publisher.join", "publisher", row.publisher.slug, role=row.role, invited_by=str(row.invited_by or ""))
    return member


# ------------------------------------------------------------- roles, leaving

def _held(publisher: Publisher, actor, pk) -> tuple[PublisherMember, PublisherMember]:
    """(the acting owner, the member it is about), both rows held: whoever
    acts is checked again once nobody else can be changing the same people."""
    rows = {row.pk: row for row in PublisherMember.objects.select_for_update().filter(publisher=publisher).select_related("user")}
    me = next((row for row in rows.values() if row.user_id == actor.pk and row.role == PublisherMember.OWNER), None)
    if me is None:
        raise Refused("Who works for a publisher is its owner's to say.")
    try:
        subject = rows.get(int(pk))
    except (TypeError, ValueError):
        subject = None
    if subject is None:
        raise Refused("This person does not work for the publisher.")
    if subject.pk == me.pk:
        raise Refused("Nobody changes their own role or takes themselves off. Ask another owner.")
    return me, subject


@transaction.atomic
def set_role(publisher: Publisher, pk, role: str, actor) -> PublisherMember:
    _, subject = _held(publisher, actor, pk)
    role = _role(role)
    if subject.role != role:
        before, subject.role = subject.role, role
        subject.save(update_fields=["role"])
        audit(actor, "publisher.member.role", "publisher", publisher.slug, member=str(subject.user), before=before, now=role)
    return subject


@transaction.atomic
def remove(publisher: Publisher, pk, actor) -> None:
    _, subject = _held(publisher, actor, pk)
    audit(actor, "publisher.member.remove", "publisher", publisher.slug, member=str(subject.user), role=subject.role)
    subject.delete()
