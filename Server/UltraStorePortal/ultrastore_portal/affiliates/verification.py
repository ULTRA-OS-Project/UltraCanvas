"""Affiliates and UltraVerify (verify/): who an affiliate is, is asked there,
once UltraVerify is switched on. Until then the programme checks a document
itself, as it always did (services.activate).

    phone_proven   whether the number is known to be theirs
    identified     whether they were met in a video call, and are of age, today
    missing        why an applicant cannot be taken in yet; "" when they can
    payee          whether the name the money goes to is the one that was checked
    move           the checks the programme made itself, as proofs over there
    asked_by       until when one who was there before is asked to be met
    not_met        those who were not
    remind         the two mails about it

**The programme learns no name and no birthday from UltraVerify**: an answer
yes or no, and a keyed hash by which a second profile of one person - or of
somebody who is banned - is found. What it had written down itself goes over as
a check that was *seen*, on its day, and is then deleted here.

New affiliates are met in a video call first. Those there before are asked to
be, within VERIFY_PUBLISHER_MONTHS (6) from the day UltraVerify was first on, as
the publishers are (store/verification.py). **Nothing of theirs stops for it**:
their links count and they are paid; the operator's list says who is overdue.

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import logging

from django.utils import timezone

from ..identity import hosts
from ..store import verification as publishers
from ..verify import people, seal
from ..verify import services as verify
from .models import AffiliateProfile

log = logging.getLogger(__name__)
enabled = verify.enabled
THERE = (AffiliateProfile.ACTIVE, AffiliateProfile.PAUSED)   # who is banned or blocked, or has left, is asked for nothing


def phone_proven(profile: AffiliateProfile) -> bool:
    return profile.phone_verified_at is not None or enabled() and people.reached_at(profile.user_id, profile.phone)


def identified(profile: AffiliateProfile) -> bool:
    return verify.identified(profile.user_id) if enabled() else profile.id_checked_at is not None


def missing(profile: AffiliateProfile) -> str:
    if not identified(profile):
        return "Their identity is not checked yet: UltraVerify meets them in a video call, and an affiliate is eighteen or older."
    return ""


def payee(profile: AffiliateProfile) -> bool | None:
    """Whether the money goes to the name that was checked; None when nobody
    can say. A company's name is another one, and may be right."""
    return people.is_called(profile.user_id, profile.legal_name) if enabled() and profile.legal_name.strip() else None


def person_of(profile: AffiliateProfile) -> str:
    """The keyed hash of who they are, as UltraVerify checked it."""
    proof = verify.identity_of(profile.user_id)
    return proof.person_hash if proof is not None else ""


def same_person(profile: AffiliateProfile, person: str) -> AffiliateProfile | None:
    """Another profile of the same person; a banned one counts, whose account is gone."""
    return AffiliateProfile.objects.filter(person_hash=person).exclude(pk=profile.pk).first() if person else None


# ------------------------------------------------------ what was there before

def move() -> int:
    """What the programme wrote down of a document itself goes to UltraVerify,
    and is deleted here. Every day; after the first there is nothing left. Of
    an account that is gone only the hash is made: it was kept because the
    person is banned."""
    if not enabled():
        return 0
    moved = 0
    for profile in AffiliateProfile.objects.exclude(id_name="").filter(id_birth_date__isnull=False).select_related("user"):
        try:
            profile.person_hash = seal.person_hash(profile.id_name, profile.id_birth_date, profile.id_country)
            if profile.user.state != profile.user.ERASED:
                people.take_over(profile.user_id, name=profile.id_name, birthday=profile.id_birth_date, document=profile.id_document, country=profile.id_country,
                                 expires=profile.id_expires, at=profile.id_checked_at or timezone.now(), by=profile.id_checked_by_id,
                                 phone=profile.phone, phone_at=profile.phone_verified_at)
        except seal.SealError as error:   # without the key nothing can be sealed: it stays where it is
            log.error("The affiliates' identity checks cannot be moved to UltraVerify: %s", error)
            break
        profile.id_name, profile.id_birth_date, profile.id_document, profile.id_country, profile.id_expires = "", None, "", "", None
        profile.save(update_fields=["person_hash", "id_name", "id_birth_date", "id_document", "id_country", "id_expires"])
        moved += 1
    return moved


def due() -> dt.date:
    return publishers.due()


def asked_by(profile: AffiliateProfile) -> dt.date | None:
    """The day until which this affiliate is asked to be met; None when nothing is asked."""
    return due() if enabled() and profile.state in THERE and not identified(profile) else None


def not_met() -> list[AffiliateProfile]:
    """Affiliates who were never met in a video call."""
    if not enabled():
        return []
    return [profile for profile in AffiliateProfile.objects.filter(state__in=THERE).select_related("user", "superaffiliate") if not identified(profile)]


def remind() -> int:
    if not enabled():
        return 0
    today, last, told = timezone.localdate(), due(), 0
    second = last - dt.timedelta(days=publishers.REMIND_DAYS)
    for profile in not_met():
        if profile.verify_told is not None and (profile.verify_told >= second or today < second) or profile.user.state != profile.user.ACTIVE:
            continue
        verify.tell(profile.user_id, "your identity, for the affiliate programme",
                    "Who is an affiliate of the store is known to it by a video call with UltraVerify. Yours was checked by the programme itself, from your document, "
                    f"before there was UltraVerify. Please have it checked there by {last:%d %B %Y}: it takes a few minutes and costs nothing. "
                    "Your links go on counting and you go on being paid. What the programme had written down of your document is in UltraVerify now, "
                    "sealed, and no longer in the programme.", hosts.verify_url("home"))
        profile.verify_told = today
        profile.save(update_fields=["verify_told"])
        told += 1
    return told
