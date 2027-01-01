"""What a person has proven, and what they do with it: their phone number,
the mark beside their name, and taking any of it back (verify/services.py has
the checks themselves).

- **The number of a phone is not kept** (methods/phone.py).
- **The mark is for adults who want it**, and it is beside one name: the one
  that was checked. It is found by a keyed hash of that name, so no page
  that shows it opens anything sealed; an account that calls itself something
  else has no mark until the names match again.
- **Nobody under 18 has a mark**, and no page says of an account why it has none.

Version: 0.2.0
"""

from __future__ import annotations

from django.contrib.auth import get_user_model
from django.utils import timezone

from .. import texts
from ..identity import hosts
from ..store.models import Setting
from ..store.services import audit
from . import constants, methods, names, seal, services, told
from .db import atomic
from .methods import person as people_of
from .methods import phone as phones
from .models import Case, Mark, PhoneCode, Proof
from .services import Refused


# ------------------------------------------------------------- what is proven

def proofs(account: int) -> dict[str, Proof]:
    """What holds today, by its kind: identity, age, phone."""
    found = {"identity": services.checked(account), "age": services.age_proof(account), "phone": phone_proof(account)}
    return {kind: proof for kind, proof in found.items() if proof is not None}


def open_check(account: int) -> Case | None:
    return Case.objects.filter(account=account, purpose=Case.IDENTITY, state__in=Case.OPEN).first()


def delete(user, kind: str) -> None:
    """A proof taken back by the person it is about. Without the identity
    check there is no mark, and they act for nobody; without their age the
    identity check is worth neither, and goes with it."""
    if kind == Proof.IDENTITY:
        services.withdraw_identity(user)
        return
    if kind not in (Proof.AGE, Proof.PHONE):
        raise Refused("There is no such proof.")
    with atomic():
        if not Proof.objects.filter(account=user.pk, kind=kind).delete()[0]:
            raise Refused("There is no such proof.")
        if kind == Proof.AGE:
            services.withdraw_identity(user)
            told.ask_anew(user.pk)
        audit(user, "verify.proof_delete", "account", str(user.pk), kind=kind)
        told.look_again(user.pk)


# ----------------------------------------------------------- the phone number

def phone_proof(account: int | None) -> Proof | None:
    return Proof.objects.valid().filter(kind=Proof.PHONE, account=account).first() if account is not None else None


class NoMoreTexts(Refused):
    """No text now: a limit is used up. Asking again changes nothing until it is not."""


def reached_at(account: int | None, number: str) -> bool:
    """Whether this number is the one that is proven to reach them."""
    proof = phone_proof(account)
    return proof is not None and seal.configured() and proof.person_hash == seal.phone_hash(number)


def send_phone_code(user, number: str) -> str:
    """A code to the number; the number as it was understood."""
    if not services.enabled():
        raise Refused("UltraVerify is not switched on.")
    cleaned = phones.clean(number)
    if not cleaned:
        raise Refused("With the country's code, digits only: +491701234567.")
    if not seal.configured() or not texts.can_send():
        raise Refused("No text can be sent at the moment. Try again in a few days.")
    with atomic():
        Setting.objects.get_or_create(key="verify.texts", defaults={"value": ""})
        Setting.objects.select_for_update().get(key="verify.texts")   # two at once, of two accounts as well, are counted one after the other
        try:
            row, code, used_up = phones.make(user.pk, cleaned)
        except phones.TooMany as refused:
            raise NoMoreTexts(str(refused)) from refused
    if row is None:
        texts.used_up(used_up)       # outside the transaction: what is written of it stays
        raise NoMoreTexts("No text can be sent at the moment. Try again tomorrow.")
    try:
        phones.send(cleaned, code)
    except texts.TextError as error:
        row.delete()                 # it did not go, and cost nothing: not one of the day's
        raise Refused(str(error)) from error
    return cleaned


def confirm_phone(user, code: str) -> Proof | None:
    """The proof when the code is the one that was sent; None when it is not:
    the caller says so, and the try stays counted."""
    with atomic():
        answer = methods.get("phone").answer({"account": user.pk, "code": code})
        if not answer.ok:
            return None
        number = answer.facts.pop("number")
        proof = services._prove(Proof.PHONE, "phone", answer, account=user.pk)
        proof.person_hash = number
        proof.save(update_fields=["person_hash"])
        PhoneCode.objects.filter(account=user.pk, used_at__isnull=True).update(expires=timezone.now())
        audit(user, "verify.phone", "account", str(user.pk), proof=proof.pk)
        return proof


# ------------------------------------------------- the mark beside their name

def is_called(account: int | None, name: str) -> bool | None:
    """Whether a name is the one that was checked, and nothing else of it;
    None when nobody can say."""
    person = services.opened_person(services.checked(account))
    return _is_their_name(name, person) if person is not None else None


def _is_their_name(shown: str, person: dict) -> bool:
    """Whether a displayed name is the one in the document. First names may be
    left out, all but one: documents have more of them than people use. The
    surname is there whole, and nothing that is not in the document."""
    words, first, surname = names.plain(shown).split(), names.plain(person["first"]).split(), names.plain(person["surname"]).split()
    left = list(words)
    for word in surname:
        if word not in left:
            return False
        left.remove(word)
    return (bool(left) or not first) and all(word in first for word in left) and len(set(left)) == len(left)


def _may(account: int) -> Proof | None:
    """The check a mark rests on: one that holds, of an adult."""
    proof = services.checked(account)
    return proof if proof is not None and services.age_over(account) >= constants.ADULT else None


def show_mark(user) -> Mark:
    with atomic():
        proof = _may(user.pk)
        if proof is None:
            raise Refused(f"The mark is for people of {constants.ADULT} or older whose identity is checked.")
        person = services.opened_person(proof)
        if person is None:
            raise Refused("Your checked name cannot be read at the moment. Try again in a few days.")
        if not _is_their_name(user.name, person):
            raise Refused(f'Your account is called "{user.display_name}", and that is not the name we checked. The mark is only beside that one: '
                          "the surname, and at least one of the first names, as your document has them. Change the name of your account first.")
        mark, _ = Mark.objects.update_or_create(account=user.pk, defaults={"name_hash": seal.name_hash(user.name)})
        audit(user, "verify.mark", "account", str(user.pk))
        return mark


def hide_mark(user) -> None:
    with atomic():
        Mark.objects.filter(account=user.pk).delete()
        audit(user, "verify.mark_end", "account", str(user.pk))


def renamed(user) -> None:
    """The account calls itself something else. Another way to write the name
    that was checked keeps the mark; any other name has none, until the names
    match again."""
    if not services.enabled():
        return
    mark = Mark.objects.filter(account=user.pk).first()
    person = services.opened_person(_may(user.pk)) if mark is not None else None
    if person is not None and _is_their_name(user.name, person):
        Mark.objects.filter(pk=mark.pk).update(name_hash=seal.name_hash(user.name))


def _holds(mark: Mark, name: str) -> Proof | None:
    if not seal.configured() or mark.name_hash != seal.name_hash(name):
        return None
    return _may(mark.account)


def marks_of(shown) -> dict[tuple[int, str], dict]:
    """The marks beside the names a page shows: for each (account, name) that
    has one - few do - {"mark", "url"}. None while the account is closed, or
    calls itself something else now; a name from before, under a review, keeps
    the mark as long as it is the checked one in another spelling."""
    shown = {(account, name) for account, name in shown if account is not None}
    if not shown or not services.enabled():
        return {}
    found = {mark.account: mark for mark in Mark.objects.filter(account__in={account for account, _ in shown})}
    if found:       # the accounts may be in another database: asked for apart
        called = dict(get_user_model().objects.filter(pk__in=found, is_active=True).values_list("pk", "name"))
        found = {account: mark for account, mark in found.items() if account in called and _holds(mark, called[account]) is not None}
    return {(account, name): {"mark": "Identity checked", "url": hosts.verify_url("person", found[account].public_id)}
            for account, name in shown if account in found and (name == called[account] or is_called(account, name))}


def mark_of(account: int, name: str) -> dict | None:
    return marks_of([(account, name)]).get((account, name))


def public_person(public_id: str) -> dict | None:
    """The page a person's mark leads to: the name their account has, and how
    and when it was checked. No birthday, no country, no account."""
    mark = Mark.objects.filter(public_id=public_id).first() if services.enabled() else None
    user = get_user_model().objects.filter(pk=mark.account, is_active=True).first() if mark is not None else None
    proof = _holds(mark, user.name) if user is not None else None
    if proof is None:
        return None
    return {"name": user.name, "mark": "Identity checked", "how": services.HOW_CHECKED.get(proof.method, ""), "strength": proof.strength, "at": proof.at, "until": proof.valid_until}


def first_and_initial(person: dict) -> str:
    """ "Dana B.": enough to ask somebody at a till for, and not their name."""
    first, surname = person["first"].split(), person["surname"]
    return f"{first[0]} {surname[0].upper()}." if first else surname


# ------------------------------------- what was checked before UltraVerify was

def take_over(account: int, *, name: str, birthday, document: str, country: str, expires, at, by: int | None, phone: str = "", phone_at=None) -> list[str]:
    """A check the affiliate programme made itself, as proofs: *seen*, on the
    day it was made, by whoever made it. What is proven here already stays.
    Raises seal.SealError without the key. Returns the kinds that were made."""
    made = []
    with atomic():
        # Somebody who was checked here, and deleted it, is not written down again.
        been = Proof.objects.filter(kind__in=(Proof.IDENTITY, Proof.AGE), account=account).exists() or Case.objects.filter(account=account, state=Case.CONFIRMED).exists()
        if name and birthday and not been:
            words = name.split()
            person = {"first": " ".join(words[:-1]), "surname": words[-1], "birthday": birthday.isoformat()}
            longest = people_of.years(timezone.localtime(at).date(), constants.IDENTITY_YEARS)
            answer = methods.Answer(True, facts={"document": document, "country": country, "expires": expires.isoformat() if expires else ""},
                                    until=min(expires, longest) if expires else longest, strength=Proof.SEEN, person=person)
            identity = services._prove(Proof.IDENTITY, "affiliates", answer, account=account)
            services._prove_age(identity, answer, case=None, by=None, same=False)
            Proof.objects.filter(account=account, kind__in=(Proof.IDENTITY, Proof.AGE)).update(at=at, by=by)
            made += [Proof.IDENTITY, Proof.AGE]
        if phone and phone_at and phone_proof(account) is None:
            proof = services._prove(Proof.PHONE, "phone", methods.Answer(True, facts={"ends": phone[-2:]}), account=account)
            Proof.objects.filter(pk=proof.pk).update(at=phone_at, person_hash=seal.phone_hash(phone))
            made.append(Proof.PHONE)
        if made:
            audit(None, "verify.take_over", "account", str(account), kinds=made)
    return made
