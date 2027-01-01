"""What a service is told about a person, and the person's own record of it
(Docs/Research/UltraVerifyDesignProposal.md, 5.6).

A service asks at the account's sign-in, by scopes:

    age_16, age_18   *yes* - or nothing
    verified_name    the name in the identity document
    organisations    the confirmed organisations the person may act for

- **A "no" is never sent.** The scope is not granted and no claim is there,
  and that is all: the same for somebody who is too young, for somebody who
  was never checked, for a check weaker than the service wants, and for
  somebody who would rather not say. Otherwise the question would find the
  children.
- **Nothing is told without the person's yes** on the consent page, for our own
  services as well (identity/views.py), and nothing any more once they take it
  back: it is looked up each time a service asks (/oauth/userinfo), and is in
  no token it keeps. Once the proof is deleted, or the account is another
  person's, a service is told of the next one only after another yes.
- **Only our own services may ask** as yet (decision V10): identity/models.py,
  Client.clean.

The answer has the form of OpenID Connect for Identity Assurance, so that an
ordinary library reads it:

    "verified_claims": {"verification": {"trust_framework": "ultraverify",
                                         "assurance_level": "met", "time": "2027-03-14T10:22:00Z"},
                        "claims": {"age_over_18": true}}

and is a list of these when what was asked for was established at different
times or in different ways.

Version: 0.2.0
"""

from __future__ import annotations

import datetime as dt
from dataclasses import dataclass, field
from urllib.parse import urlencode

from django.core import signing
from django.db import transaction
from django.utils import timezone

from ..identity import hosts
from ..identity.models import SCOPES, VERIFIED, Client, Consent
from ..store.services import audit
from . import constants, services
from .methods import months_from
from .methods import person as people_of
from .models import Disclosure, Proof

AGE_SCOPES = {"age_16": 16, "age_18": 18}


@dataclass
class Statement:
    scope: str
    strength: str
    at: dt.datetime
    claims: dict
    text: str                                  # for the person, who reads it before they say yes
    about: list = field(default_factory=list)  # the organisations it names


def statement(account: int, scope: str, least: str = Proof.SEEN) -> Statement | None:
    """What can be said of somebody today; None for anything short of that."""
    if not services.enabled():
        return None
    if scope in AGE_SCOPES:
        proof, years = services.age_proof(account), AGE_SCOPES[scope]
        if proof is None or not proof.at_least(least) or proof.facts["over"] < years:
            return None
        return Statement(scope, proof.strength, proof.at, {f"age_over_{years}": True}, f"That you are {years} or older, and nothing else about your age")
    identity = services.checked(account, least)
    if identity is None:
        return None
    if scope == "verified_name":
        person = services.opened_person(identity)
        if person is None:
            return None
        name = people_of.full_name(person)
        return Statement(scope, identity.strength, identity.at, {"name": name, "given_name": person["first"], "family_name": person["surname"]}, f"Your name as your document has it: {name}")
    if scope == "organisations":
        rows = services.acts_for(account)
        if not rows:
            return None
        return Statement(scope, identity.strength, identity.at, {"organisations": [{key: row[key] for key in ("id", "name", "kind", "country", "url")} for row in rows]},
                         "That you may act for " + ", ".join(row["name"] for row in rows), [row["id"] for row in rows])
    return None


def asked(scopes) -> list[str]:
    return [scope for scope in VERIFIED if scope in set(scopes)]


def available(scopes) -> set[str]:
    """Without what belongs to UltraVerify, while it is off."""
    return set(scopes) if services.enabled() else set(scopes) - {*VERIFIED, "verify"}


def discovery() -> dict:
    """Its part of the account's OpenID Connect document."""
    if not services.enabled():
        return {}
    return {"verified_claims_supported": True, "trust_frameworks_supported": ["ultraverify"],
            "claims_in_verified_claims_supported": ["age_over_16", "age_over_18", "name", "given_name", "family_name", "organisations"],
            "ultraos_verify_api": hosts.verify_root() + "/v1/verify"}


def questions(user, client: Client, consent: Consent | None, scopes) -> list[dict]:
    """The boxes of the consent page. What was ticked before is ticked again;
    anything else only the person ticks."""
    said = sayable(user, client, scopes)
    return [{"scope": scope, "text": said[scope].text if scope in said else SCOPES[scope], "sayable": scope in said, "ticked": consent is not None and consent.covers({scope})}
            for scope in asked(scopes)]


BACK_SALT, BACK_AGE = "ultrastore-portal.verify.back", 3600


def get_url(client: Client, scopes, back: str) -> str:
    """The page that leads through the check a service asked for, and back to
    its question: the way back is signed, so the page sends nobody anywhere else."""
    return hosts.verify_url("get") + "?" + urlencode({"for": signing.dumps({"client": client.client_id, "what": asked(scopes), "back": back}, salt=BACK_SALT, compress=True)}) if asked(scopes) else ""


def came_for(value: str) -> dict | None:
    try:
        return signing.loads(value, salt=BACK_SALT, max_age=BACK_AGE)
    except signing.BadSignature:
        return None


def sayable(user, client: Client, scopes) -> dict[str, Statement]:
    """What of it this service could be told today."""
    found = {scope: statement(user.pk, scope, client.verify_least) for scope in asked(scopes)}
    return {scope: said for scope, said in found.items() if said is not None}


def settled(user, client: Client, consent: Consent | None, scopes) -> bool:
    """Whether the person need not be asked: they said yes to each of these
    before, and each can be said still."""
    wanted = set(asked(scopes))
    return not wanted or (consent is not None and consent.covers(wanted) and set(sayable(user, client, wanted)) == wanted)


def verified_claims(user, client: Client, scopes) -> dict:
    """{"verified_claims": ...} for the userinfo answer, and {} when there is
    nothing to say. What is said is written down."""
    wanted = asked(scopes)
    consent = Consent.objects.filter(user=user, client=client).first() if wanted and services.enabled() else None
    if consent is None:
        return {}
    said = sayable(user, client, [scope for scope in wanted if consent.covers({scope})])
    groups: dict[tuple, dict] = {}
    for row in said.values():
        _write_down(user.pk, client, row)
        when = row.at.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        group = groups.setdefault((row.strength, when), {"verification": {"trust_framework": "ultraverify", "assurance_level": row.strength, "time": when}, "claims": {}})
        group["claims"].update(row.claims)
    out = list(groups.values())
    return {"verified_claims": out[0] if len(out) == 1 else out} if out else {}


# ---------------------------------------------------------- who was told what

def _write_down(account: int, client: Client, said: Statement) -> None:
    now = timezone.now()
    row = Disclosure.objects.filter(account=account, client=client.client_id, scope=said.scope, ended_at__isnull=True).first()
    if row is not None and row.strength == said.strength and row.about == said.about:
        Disclosure.objects.filter(pk=row.pk).update(last_at=now)
        return
    if row is not None:   # the same question, and another answer: a line of its own
        Disclosure.objects.filter(pk=row.pk).update(ended_at=now)
    Disclosure.objects.create(account=account, client=client.client_id, client_name=client.name, scope=said.scope, strength=said.strength, about=said.about,
                              first_at=now, last_at=now)


def told(account: int):
    return Disclosure.objects.filter(account=account)


def take_back(user, pk: int) -> Disclosure:
    """The service is told this no more: the consent loses it, and the next
    time it asks at a sign-in the person is asked again."""
    with transaction.atomic():
        row = told(user.pk).filter(pk=pk, ended_at__isnull=True).first()
        if row is None:
            raise services.Refused("That is taken back already.")
        _unsay(Consent.objects.filter(user=user, client__client_id=row.client), {row.scope})
        _end(told(user.pk).filter(client=row.client, scope=row.scope), by_person=True)
        audit(user, "verify.told_end", "oidc_client", row.client, scope=row.scope)
        return row


def _unsay(consents, scopes: set) -> None:
    for consent in consents.select_for_update():
        consent.scope = " ".join(scope for scope in consent.scope.split() if scope not in scopes)
        consent.save(update_fields=["scope"])


def ask_anew(account: int, scopes=VERIFIED) -> None:
    """What the person said yes to is not what would be told now: no service
    hears the new of it before they are asked again."""
    with transaction.atomic():
        _unsay(Consent.objects.filter(user_id=account), set(scopes))
        _end(told(account).filter(scope__in=list(scopes)), by_person=False)


def declined(user, client: Client, scopes) -> None:
    """What they said no to on the consent page, whatever they said before."""
    _end(told(user.pk).filter(client=client.client_id, scope__in=scopes), by_person=True)


def service_forgotten(user, client_id: str) -> None:
    """Its access to the account was taken back altogether (identity/provider.py)."""
    _end(told(user.pk).filter(client=client_id), by_person=True)


def _end(rows, by_person: bool) -> None:
    rows.filter(ended_at__isnull=True).update(ended_at=timezone.now(), ended_by_person=by_person)


def look_again(account: int) -> None:
    """A proof went or got another: what can be said no longer ends in the
    record as well. The service hears nothing of it by itself; it gets no
    answer the next time it asks."""
    rows = told(account).filter(ended_at__isnull=True)
    least = dict(Client.objects.filter(client_id__in=[row.client for row in rows]).values_list("client_id", "verify_least"))
    _end(told(account).filter(pk__in=[row.pk for row in rows if statement(account, row.scope, least.get(row.client, Proof.MET)) is None]), by_person=False)


def forget_old() -> int:
    """The daily run: what ended meanwhile is marked, and what is older than its months goes."""
    for account in set(Disclosure.objects.filter(ended_at__isnull=True).values_list("account", flat=True)):
        look_again(account)
    since = months_from(timezone.localdate(), -constants.TOLD_MONTHS)
    return Disclosure.objects.filter(last_at__date__lt=since).delete()[0]
