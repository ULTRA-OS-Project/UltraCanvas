"""Publishers and UltraVerify (verify/): a publisher - a merchant, a supplier
- is verified when it points at a confirmed organisation one of its owners
acts for, or at the checked identity of an owner who sells alone.

    since          the day UltraVerify was first on: what the months are counted from
    verified       whether it is, today
    missing        why a new publisher cannot be approved yet; "" when it can
    overdue        its months are over: nothing new goes on sale until it is verified
    mark_of        what buyers see
    choose, drop   an owner says what the publisher stands for
    remind         the two mails to those that were there before (the daily run)

New publishers are verified before they are approved. One that was there
before has VERIFY_PUBLISHER_MONTHS (6). **Nothing it has in the store is taken
down, ever, and an update to what is there goes through** - it may be the one
that closes a security hole; what waits is a new app or a new product.
Whoever only advertises is not asked: each of their ads is looked at.

With UltraVerify off everybody counts as verified and nobody has a mark.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt

from django.conf import settings
from django.db import transaction
from django.utils import timezone

from ..identity import hosts
from ..verify import services as verify
from ..verify.methods import months_from
from .models import Publisher, PublisherMember, Setting

SINCE = "verify.since"
REMIND_DAYS = 30


def since() -> dt.date:
    row, _ = Setting.objects.get_or_create(key=SINCE, defaults={"value": timezone.localdate().isoformat()})
    return dt.date.fromisoformat(row.value)


def due() -> dt.date:
    """The last day for those that were there before."""
    return months_from(since(), settings.VERIFY_PUBLISHER_MONTHS)


def _owners(publisher: Publisher) -> list[int]:
    return list(publisher.members.filter(role=PublisherMember.OWNER).values_list("user_id", flat=True))


def organisation_of(publisher: Publisher) -> dict | None:
    """The confirmed organisation it stands for - while an owner of the
    publisher still acts for it."""
    if not publisher.verified_organisation:
        return None
    if not any(verify.may_act(owner, publisher.verified_organisation) for owner in _owners(publisher)):
        return None
    return verify.mark(publisher.verified_organisation)


def is_person(publisher: Publisher) -> bool:
    return publisher.verified_account is not None and publisher.verified_account in _owners(publisher) and verify.identified(publisher.verified_account)


def verified(publisher: Publisher) -> bool:
    return not verify.enabled() or organisation_of(publisher) is not None or is_person(publisher)


def missing(publisher: Publisher) -> str:
    if verified(publisher):
        return ""
    return "Not verified yet: a new publisher says on its Verification page which confirmed organisation it is, or that it is a person whose identity is checked."


def overdue(publisher: Publisher) -> bool:
    return not verified(publisher) and timezone.localdate() > due()


def mark_of(publisher: Publisher) -> dict | None:
    """What buyers see: an organisation's mark always, a person's only when
    they want it."""
    if publisher is None or not verify.enabled():
        return None
    found = organisation_of(publisher)
    if found is not None:
        return found
    if publisher.verified_shown and is_person(publisher):
        return {"mark": "Identified person", "name": publisher.name, "url": hosts.verify_url("home")}
    return None


def shown_to_operator(publisher: Publisher) -> dict | None:
    """Who it is, whether buyers see it or not."""
    if not verify.enabled():
        return None
    return organisation_of(publisher) or ({"id": ""} if is_person(publisher) else None)


def choose(publisher: Publisher, user, what: str, shown: bool = False) -> None:
    """`what` is an organisation's public id, or "me". Raises verify.Refused."""
    if user.pk not in _owners(publisher):
        raise verify.Refused("Only an owner of the publisher says who it is.")
    if what == "me":
        if not verify.identified(user.pk):
            raise verify.Refused("Your identity is not checked yet.")
        publisher.verified_account, publisher.verified_organisation, publisher.verified_shown = user.pk, "", shown
    elif verify.may_act(user.pk, what):
        publisher.verified_account, publisher.verified_organisation, publisher.verified_shown = None, what, False
    else:
        raise verify.Refused("You do not act for that organisation, or it is not confirmed.")
    _save(publisher, user, "person" if what == "me" else what)


def drop(publisher: Publisher, user) -> None:
    if user.pk not in _owners(publisher):
        raise verify.Refused("Only an owner of the publisher says who it is.")
    publisher.verified_account, publisher.verified_organisation, publisher.verified_shown = None, "", False
    _save(publisher, user, "")


def _save(publisher: Publisher, user, what: str) -> None:
    from .services import audit

    with transaction.atomic():
        publisher.save(update_fields=["verified_account", "verified_organisation", "verified_shown", "updated"])
        audit(user, "publisher.verification", "publisher", publisher.slug, what=what)


def account_erased(user) -> None:
    Publisher.objects.filter(verified_account=user.pk).update(verified_account=None, verified_shown=False)


def remind() -> int:
    """Those that were there before are told at the start, and once more
    before their months are over."""
    from .services import notify

    today, last, told = timezone.localdate(), due(), 0
    second = last - dt.timedelta(days=REMIND_DAYS)
    page = hosts.store_root() + "/console/verification/"
    for publisher in Publisher.objects.filter(state=Publisher.APPROVED, advertiser_only=False):
        if publisher.verify_told is not None and (publisher.verify_told >= second or today < second) or verified(publisher):
            continue
        notify(publisher, "show who you are", f"Every publisher and merchant in the store shows who it is: a confirmed company, or a person whose identity was checked. "
               f"It costs nothing. Please do it by {last:%d %B %Y}. Nothing of yours is taken down, and updates go on; from that day on a new app or a new product "
               f"waits until it is done.\n\nHere: {page}")
        publisher.verify_told = today
        publisher.save(update_fields=["verify_told"])
        told += 1
    return told
