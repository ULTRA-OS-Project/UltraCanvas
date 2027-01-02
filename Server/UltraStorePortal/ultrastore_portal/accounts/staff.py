"""Who is an operator, and in which roles: the Staff page's side of it
(web/operator_staff.py). An admin's to say (`staff.manage`, roles.py), and
written to the audit log, each time.

- **An operator is invited.** The mail goes to the address; whoever opens its
  link signed in with that address's account becomes an operator with the
  roles of the invitation. Nobody is made one without knowing it, and an
  invitation is good for INVITATION_DAYS and once.
- **Nobody changes their own roles**, and one admin always stays: two who
  take the role from each other at the same moment do not both succeed.
- **No role left: no operator.** The sign-ins at the team's applications end
  with it. The account itself stays a person's account like any other.
- **Signed out everywhere** (`end_everywhere`): every browser, every
  application, every service - what a new password ends, without one.
"""

from __future__ import annotations

import datetime as dt

from django.conf import settings
from django.core import signing
from django.core.mail import send_mail
from django.db import transaction
from django.template.loader import render_to_string
from django.utils import timezone

from ..identity import hosts
from . import addresses, two_factor
from .models import OperatorSession, StaffInvitation, User
from .roles import named

INVITATION_SALT = "ultrastore-portal.staff-invitation"
INVITATION_DAYS = StaffInvitation.DAYS
CHANGE = "staff.manage"


class Refused(Exception):
    """What the rules do not allow; the words are for the operator."""


def _audit(actor, action: str, subject, **detail) -> None:
    from ..store.services import audit

    audit(actor, action, "account", str(getattr(subject, "pk", "") or subject), **detail)


def _may(actor) -> None:
    if not actor.may(CHANGE):
        raise Refused("Who is an operator is an admin's to say.")


def _roles(roles) -> list[str]:
    given = list(roles)
    kept = named(given)
    if len(kept) != len(set(given)):
        raise Refused("There is no such role.")
    return kept


def members() -> list[dict]:
    """Every operator with their roles, their second factor and how many
    sign-ins they have at the team's applications now."""
    now = timezone.now()
    rows = []
    for user in User.objects.filter(is_staff=True).order_by("email").prefetch_related("operator_sessions"):
        on = two_factor.is_on(user)
        rows.append({"user": user, "roles": user.roles, "factor": on, "due": None if on else user.second_factor_due,
                     "late": not on and user.second_factor_due is not None and user.second_factor_due <= timezone.localdate(),
                     "sessions": sum(1 for s in user.operator_sessions.all() if s.ended is None and s.expires > now)})
    return rows


# ------------------------------------------------------------ an invitation

@transaction.atomic
def invite(email: str, roles, actor) -> StaffInvitation:
    _may(actor)
    email, roles = (email or "").strip().lower(), _roles(roles)
    if "@" not in email or len(email) > 254:
        raise Refused("That is not an email address.")
    if not roles:
        raise Refused("Choose at least one role.")
    subject = addresses.account_of(email)
    if subject is not None and subject.is_staff:
        raise Refused("This is an operator already: change their roles below.")
    StaffInvitation.objects.filter(email=email, accepted__isnull=True, withdrawn__isnull=True).update(withdrawn=timezone.now())
    row = StaffInvitation.objects.create(email=email, roles=roles, invited_by=actor)
    link = hosts.store_address("operator:join", signing.dumps({"i": row.pk}, salt=INVITATION_SALT))
    words = render_to_string("mail/staff_invitation.txt", {"by": actor.display_name, "roles": roles, "link": link, "days": INVITATION_DAYS,
                                                           "account": subject is not None, "signup": hosts.account_url("signup")})
    transaction.on_commit(lambda: send_mail("UltraStore: join the team", words, None, [email]))
    _audit(actor, "staff.invite", f"invitation {row.pk}", roles=roles)   # the address is the invitation's, and goes with it
    return row


def waiting_invitations() -> list[StaffInvitation]:
    return [row for row in StaffInvitation.objects.filter(accepted__isnull=True, withdrawn__isnull=True).select_related("invited_by") if row.good and _stands(row)]


@transaction.atomic
def withdraw(pk: int, actor) -> None:
    _may(actor)
    row = StaffInvitation.objects.select_for_update().filter(pk=pk, accepted__isnull=True, withdrawn__isnull=True).first()
    if row is None:
        raise Refused("There is no such invitation any more.")
    row.withdrawn = timezone.now()
    row.save(update_fields=["withdrawn"])
    _audit(actor, "staff.withdraw", f"invitation {row.pk}")


def invitation_of(token: str) -> StaffInvitation | None:
    """The invitation a mailed link names, while it is good."""
    try:
        pk = int(signing.loads(token, salt=INVITATION_SALT, max_age=INVITATION_DAYS * 24 * 3600)["i"])
    except (signing.BadSignature, KeyError, TypeError, ValueError):
        return None
    row = StaffInvitation.objects.select_related("invited_by").filter(pk=pk).first()
    return row if row is not None and row.good and _stands(row) else None


def _stands(row: StaffInvitation) -> bool:
    """An invitation is worth as much as whoever sent it may say today."""
    return row.invited_by is not None and row.invited_by.may(CHANGE)


@transaction.atomic
def accept(invitation: StaffInvitation, user) -> None:
    """The person the invitation went to, signed in with that address."""
    row = StaffInvitation.objects.select_for_update().get(pk=invitation.pk)
    subject = User.objects.select_for_update().get(pk=user.pk)
    if not row.good or not _stands(row):
        raise Refused("This invitation is not good any more. Ask for another one.")
    if subject.email != row.email or not subject.email_verified:
        raise Refused(f"The invitation went to {row.email}. Sign in with that account.")
    if subject.is_staff:
        raise Refused("You are an operator already.")
    subject.is_staff, subject.operator_roles, subject.second_factor_due = True, named(row.roles), None
    subject.save()   # the day by which the second factor has to be on is set with it (models.py)
    row.accepted = timezone.now()
    row.save(update_fields=["accepted"])
    _audit(subject, "staff.join", subject, roles=subject.operator_roles, invited_by=str(row.invited_by or ""))


# ------------------------------------------------------ what somebody may do

@transaction.atomic
def set_roles(pk: int, roles, actor) -> User:
    """Other roles for an operator; none at all takes them off the team."""
    _may(actor)
    roles = _roles(roles)
    # Every operator's row is held: two admins who take the role from each
    # other at the same moment are decided one after the other.
    team = {user.pk: user for user in User.objects.select_for_update().filter(is_staff=True)}
    subject, me = team.get(pk), team.get(actor.pk)
    if subject is None:
        raise Refused("This is not an operator.")
    if me is None or not me.may(CHANGE):
        raise Refused("Who is an operator is an admin's to say.")
    if subject.pk == actor.pk:
        raise Refused("Nobody changes their own roles. Ask another admin.")
    if subject.is_superuser and not roles:
        raise Refused("This account looks after the server itself (a superuser). That is taken back on the server first.")
    before = subject.roles
    if before == roles:
        return subject
    subject.operator_roles = roles
    if not roles:
        subject.is_staff, subject.second_factor_due = False, None
        OperatorSession.objects.filter(user=subject, ended__isnull=True).update(ended=timezone.now())
    subject.save()
    _audit(actor, "staff.roles", subject, before=before, now=roles)
    return subject


def set_shown_name(subject, name: str, actor) -> None:
    """The name people read beside an operator's answers: the operator's
    own to choose, and an admin's."""
    if subject.pk != actor.pk:
        _may(actor)
    name = " ".join((name or "").split())
    if len(name) > 80 or "@" in name:
        raise Refused("A name of at most 80 characters, and not an address.")
    if name == subject.operator_name:
        return
    subject.operator_name = name
    subject.save(update_fields=["operator_name"])
    _audit(actor, "staff.shown_name", subject, name=name)


# ------------------------------------------------------------- the sign-ins

def sign_ins(subject) -> dict:
    """Where an account is signed in now: at the team's applications, and in
    browsers (a browser's record says since when, not which)."""
    from ..identity.models import SignIn

    fresh = timezone.now() - dt.timedelta(seconds=settings.SESSION_COOKIE_AGE)
    return {"applications": list(OperatorSession.objects.filter(user=subject, ended__isnull=True, expires__gt=timezone.now())),
            "browsers": list(SignIn.objects.filter(user=subject, ended__isnull=True, created__gt=fresh)[:20])}


def end_application(subject, pk: int, actor) -> bool:
    if subject.pk != actor.pk:
        _may(actor)
    done = OperatorSession.objects.filter(pk=pk, user=subject, ended__isnull=True).update(ended=timezone.now()) > 0
    if done:
        _audit(actor, "account.sign_in_ended", subject)
    return done


@transaction.atomic
def end_everywhere(subject, keep_sid: str = "") -> None:
    """Signed out of every browser, every application and every service -
    all a new password ends. Who may ask for it is the caller's to check."""
    from ..identity import provider

    provider.password_changed(subject, keep_sid=keep_sid)
    OperatorSession.objects.filter(user=subject, ended__isnull=True).update(ended=timezone.now())
