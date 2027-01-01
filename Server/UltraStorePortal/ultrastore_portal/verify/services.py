"""UltraVerify's cases: organisations, the people who act for them, and
everybody who wants to be checked. What a person has and shows is people.py,
what a service is told told.py, the code to show show.py.

An organisation is confirmed when three questions are answered
(Docs/Research/UltraVerifyDesignProposal.md, 5.3):

    exists   it is in its register, and an operator read the entry
    them     a letter to the address **in that entry** reached them
    acts     this person may act for it: an operator looked at the authority,
             and saw the person and their document in a video call

What no call here gets around:

- **A machine gathers, a person decides.** A code, a file, VIES's answer make
  the proofs they are; what takes judgement is a verifier's. Nothing refuses
  anybody by itself, and a service that does not answer leaves a case as it is.
- **Only a verifier decides** - the role, and the second factor on
  (`_verifier`) - and never on what is their own.
- **Universities and public authorities need two of them**, two different ones.
- **A refusal has its reason and can be answered once**; a second verifier
  decides then.
- **A person is *met* in a video call or *seen* on a picture.** Only *met* is
  enough to act for an organisation, and only from 18. Nobody under 16 is
  checked, and no child is asked for a document.
- **A letter goes to the record's address.** The application has no field for
  one; a record that changes ends the letter and the proof of the address.
- **Names and birthdays are sealed** (seal.py), and so is what an operator
  notes about people; opened one at a time for an open case, each time with a
  row in the audit log. The log holds numbers and public ids, never what
  somebody typed: a trader's register entry and domain have their name in them.
- **While a confirmation is looked at again, it says what was confirmed**: the
  entry read anew is shown to nobody before a verifier confirms it.

Everything another module may ask is here too - `acts_for`, `may_act`,
`identified`, `mark`, `public` - and takes an account's number and a public
id. No other module reads the tables.

Version: 0.2.0 - identity and age for everybody from 16, by call or picture; left_over
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import json
import logging
from contextlib import suppress
from dataclasses import dataclass, field

from django.conf import settings
from django.contrib.auth import get_user_model
from django.core.mail import send_mail
from django.db import transaction
from django.db.models import Q
from django.template.loader import render_to_string
from django.utils import timezone

from ..accounts import two_factor
from ..accounts.roles import allowed
from ..identity import hosts
from ..store.services import audit
from . import constants, methods, names, seal
from .constants import KINDS
from .db import atomic
from . import told
from .methods import document as papers
from .methods import domain as domains
from .methods import letter as letters
from .methods import person as people_of
from .methods import months_from, vies
from .models import Call, Case, Disclosure, Evidence, Invitation, Letter, Mark, Message, Organisation, PhoneCode, Proof, Representative

log = logging.getLogger(__name__)

PERMISSION = "verify.decide"
SAME, OTHER = "same", "other"   # record_call: who the document of a second check shows


class Refused(Exception):
    """What the state or the rules do not allow; the words are for the person."""


def enabled() -> bool:
    return settings.VERIFY


# ------------------------------------------------------------------ who may

def why_not(user) -> str:
    """Why this operator may not decide on checks or open what is sealed; ""
    when they may."""
    if not allowed(getattr(user, "role", ""), PERMISSION):
        return "Only a verifier decides on checks. It is a role of its own: an admin is none by being an admin."
    if not two_factor.is_on(user):
        return "Turn on two-factor sign-in on your account's page first: a verifier needs it."
    return ""


def _verifier(user, case: Case | None = None, organisation: Organisation | None = None) -> None:
    refusal = why_not(user)
    if refusal:
        raise Refused(refusal)
    organisation = organisation or (case.organisation if case is not None else None)
    if (case is not None and case.account == user.pk) or (organisation is not None and is_representative(user.pk, organisation)):
        raise Refused("This is your own. Another verifier decides on it.")


def is_representative(account: int, organisation: Organisation) -> bool:
    return organisation.representatives.filter(account=account, ended_at__isnull=True).exists()


def _locked(case: Case, *, open_: bool = True) -> Case:
    """The case as it is now, held until the transaction ends."""
    case = Case.objects.select_for_update().get(pk=case.pk)
    if open_ and not case.is_open:
        raise Refused(f"This case is {case.get_state_display().lower()}: nothing in it changes any more.")
    return case


def _hold(user, organisations) -> None:
    """The open checks of an account and of these organisations, held in the
    order `confirm` takes them: a decision being made at this moment is done
    first and seen here, or finds its case closed."""
    organisations = list(organisations)
    list(Case.objects.select_for_update().filter(Q(account=user.pk) | Q(organisation__in=organisations), state__in=Case.OPEN).order_by("pk"))
    list(Organisation.objects.select_for_update().filter(pk__in=organisations).order_by("pk"))


def _acted_for(user) -> list[int]:
    return list(Representative.objects.filter(account=user.pk, ended_at__isnull=True).values_list("organisation_id", flat=True))


def _undecided(case: Case, operator) -> Case:
    """An open case this verifier may work on. One that was refused and
    answered is a second verifier's to take up first (resume)."""
    _verifier(operator, case)
    case = _locked(case)
    if case.replied:
        raise Refused("The applicant answered a refusal. Decide on that first.")
    return case


# ------------------------------------------------------------ the questions

@dataclass
class Question:
    key: str
    text: str
    answered: bool
    how: str = ""
    missing: str = ""


def identity_of(account: int | None) -> Proof | None:
    """The identity check of an account that holds and is good for acting: an
    adult who was met, or proved it. *Seen* is not enough."""
    proof = checked(account, Proof.MET)
    return proof if proof is not None and age_over(account) >= constants.ADULT else None


def checked(account: int | None, least: str = Proof.SEEN) -> Proof | None:
    """The identity check of an account that holds, and is at least this strong."""
    if account is None:
        return None
    proof = Proof.objects.valid().filter(kind=Proof.IDENTITY, account=account).order_by("-id").first()
    return proof if proof is not None and proof.at_least(least) else None


def age_proof(account: int | None) -> Proof | None:
    """What is proven of somebody's age. People get older: while the birthday
    it was worked out from is sealed here, a proof that says 16 says 18 from
    that day on - not by the birthday of a weaker check that came later."""
    proof = Proof.objects.valid().filter(kind=Proof.AGE, account=account).order_by("-id").first() if account is not None else None
    if proof is not None and proof.facts["over"] < constants.ADULT:
        identity = Proof.objects.filter(kind=Proof.IDENTITY, account=account, withdrawn_at__isnull=True).order_by("-id").first()
        person = opened_person(identity) if identity is not None and identity.at_least(proof.strength) else None
        now = people_of.old_enough(dt.date.fromisoformat(person["birthday"]), timezone.localdate()) if person else 0
        if now > proof.facts["over"]:
            proof.facts = {**proof.facts, "over": now}
            Proof.objects.filter(pk=proof.pk).update(facts=proof.facts)   # it may be deleted at this moment
    return proof


def age_over(account: int | None) -> int:
    proof = age_proof(account)
    return proof.facts["over"] if proof is not None else 0


def opened_person(proof: Proof | None) -> dict | None:
    """{"first", "surname", "birthday"}, for the portal's own sums: a program
    compares a name or an age, and shows nobody what it read. An operator
    opens one with `open_person`. None without the key, or the proof."""
    if proof is None or not proof.sealed:
        return None
    try:
        opened = seal.unseal("person " + proof.seal_id, proof.sealed)
    except seal.SealError:
        return None
    return json.loads(opened) if opened is not None else None


def _identity_in(case: Case) -> Proof | None:
    """The same, as a case needs it: somebody who asks for a new check before
    the last one ends is met again."""
    if case.organisation_id or not case.about_a_person:
        return identity_of(case.account)
    identity = checked(case.account, Proof.SEEN if case.way == Case.PICTURE else Proof.MET)
    return identity if identity is None or identity.at >= case.created else None


def ends_soon(proof: Proof | None) -> bool:
    return proof is not None and proof.valid_until is not None and proof.valid_until <= timezone.localdate() + dt.timedelta(days=constants.RENEW_BEFORE_DAYS)


def _representative(organisation: Organisation, account: int | None) -> Representative | None:
    if account is None:
        return None
    return organisation.representatives.filter(account=account, ended_at__isnull=True).order_by("-id").first()


def _vouching(organisation: Organisation) -> int:
    """How many of those whose own authority was checked have an identity
    check that holds today."""
    rows = organisation.representatives.filter(ended_at__isnull=True, basis__in=Representative.CHECKED)
    return sum(identity_of(account) is not None for account in set(rows.values_list("account", flat=True)))


def _address_proof(organisation: Organisation, record: Proof | None) -> Proof | None:
    """The proof of the address, as long as it is the one in the record."""
    proof = organisation.proof(Proof.ADDRESS)
    return proof if proof is not None and record is not None and proof.facts.get("address") == record.facts.get("address") else None


def _record_of(case: Case) -> Proof | None:
    """The record a case is decided on: when a confirmation is looked at
    again, one that was read since then."""
    record = case.organisation.record
    return record if record is None or case.purpose != Case.RENEWAL or record.at >= case.created else None


def questions(case: Case) -> list[Question]:
    if case.about_a_person:
        identity = _identity_in(case)
        picture = case.way == Case.PICTURE
        return [Question("identity", "Who is this person?", identity is not None, (HOW_CHECKED[identity.method] + ".") if identity else "",
                         "A look at the picture of the document." if picture else "The video call.")]
    organisation, kind = case.organisation, case.organisation.kind_of
    record = _record_of(case)
    address = _address_proof(organisation, record)
    out = [
        Question("exists", "Does it exist?", record is not None,
                 f"{record.facts['register']} {record.facts['number']}".strip() + f", read on {timezone.localtime(record.at):%Y-%m-%d}" if record else "", kind.exists),
        Question("them", "Is it really them?", address is not None,
                 f"The code from the letter was entered on {timezone.localtime(address.at):%Y-%m-%d}." if address else "",
                 "A code by letter to the address in the record."),
    ]
    if case.purpose == Case.RENEWAL:
        acting = _vouching(organisation)
        out.append(Question("acts", "Does somebody act for it?", acting > 0, f"{acting} {'person' if acting == 1 else 'people'}, with an identity check that holds." if acting else "",
                            "Somebody whose authority we checked, with an identity check that holds."))
        return out
    representative, identity = _representative(organisation, case.account), identity_of(case.account)
    how = [representative.get_basis_display()] if representative else []
    if identity:
        how.append(f"identity checked on {timezone.localtime(identity.at):%Y-%m-%d}")
    missing = [] if representative else [kind.acts]
    if not identity:
        missing.append("The video call.")
    out.append(Question("acts", "May this person act for it?", bool(representative and identity), ", ".join(how), " ".join(missing)))
    return out


def open_questions(case: Case) -> list[Question]:
    return [question for question in questions(case) if not question.answered]


HOW_CHECKED = {"call": "Met in a video call", "picture": "An operator looked at a picture of the document", "affiliates": "An operator looked at the document"}


@dataclass
class Todo:
    """What can be done now, by whom. The keys are the pages' sections."""

    operator: dict[str, str] = field(default_factory=dict)
    applicant: dict[str, str] = field(default_factory=dict)
    asked: bool = False      # an operator asked something: the case waits for the answer


def current_call(case: Case) -> Call | None:
    call = case.calls.first()
    return call if call is not None and call.state in (Call.ASKED, Call.SET) else None


def todo(case: Case) -> Todo:
    out = Todo()
    if not case.is_open:
        return out
    if case.replied:
        out.operator["reply"] = "Decide on the reply to the refusal"
        return out
    last = case.messages.filter(kind__in=(Message.ASK, Message.ANSWER)).last()
    out.asked = last is not None and last.kind == Message.ASK
    if out.asked:
        out.applicant["answer"] = "Answer the operator's question"
    organisation = case.organisation
    if not case.about_a_person:
        record = _record_of(case)
        if record is None:
            out.operator["record"] = "Look up the register entry"
        elif _address_proof(organisation, record) is None:
            if letters.live(case) is not None:
                out.applicant["code"] = "Enter the code from the letter"
            elif case.letter_wanted:
                out.operator["letter"] = "Print and send the letter"
            else:
                out.applicant["letter"] = "Ask for another letter"
        if case.purpose == Case.ORGANISATION and _representative(organisation, case.account) is None:
            if case.said.get("how") == Representative.AUTHORITY and not case.evidence.exists():
                out.applicant["paper"] = "Send the written authority"
            else:
                out.operator["acts"] = "Decide whether the person may act"
        if case.purpose == Case.RENEWAL and not _vouching(organisation):
            out.applicant["identity"] = "Have your identity checked again"
    if case.way == Case.PICTURE and _identity_in(case) is None:
        if case.evidence.exists():
            out.operator["picture"] = "Look at the picture of the document"
        else:
            out.applicant["picture"] = "Send the picture of your document"
    elif case.purpose != Case.RENEWAL and _identity_in(case) is None:
        call = current_call(case)
        if call is None:
            out.applicant["call"] = "Say when a video call suits you"
        elif call.state == Call.ASKED:
            out.operator["call"] = "Set the time of the video call"
        elif call.at <= timezone.now():
            out.operator["held"] = "Write down the video call"
        else:
            out.applicant["meet"] = "Be there for the video call"
    if not out.operator and not out.applicant:
        out.operator["confirm"] = "Confirm" if case.first_by is None else "Confirm, as the second operator"
    return out


def _settle(case: Case) -> Case:
    """Whom the case waits for now. An operator's question parks it with the
    applicant; otherwise it is an operator's while there is something they can do."""
    if not case.is_open:
        return case
    if case.about_a_person and not case.replied and _identity_in(case) is not None:
        if case.organisation_id:
            _appoint(case)
        else:
            _close(case, Case.CONFIRMED)
        return case
    what = todo(case)
    state = Case.OPERATOR if what.operator and not what.asked else Case.APPLICANT
    if state != case.state:
        case.state, case.since = state, timezone.now()
    case.save()
    return case


def _close(case: Case, state: str, operator=None) -> None:
    """The case is over: with it go the papers, the codes and the calls."""
    now = timezone.now()
    case.state, case.since, case.decided_at = state, now, now
    case.decided_by = operator.pk if operator is not None else None
    case.save()
    papers.remove(case.evidence.all())
    letters.void(case)
    case.calls.filter(state__in=(Call.ASKED, Call.SET)).update(state=Call.OVER, link="")


# -------------------------------------------------------------------- mails

def tell(account: int | None, subject: str, text: str, url: str = "") -> None:
    """A mail to a person, once what it reports is committed. One that cannot
    be sent undoes nothing."""
    def send() -> None:
        user = get_user_model().objects.filter(pk=account, erased_at__isnull=True).first() if account is not None else None
        if user is None:
            return
        _mail(user.email, user.display_name, subject, text, url)

    transaction.on_commit(send)


def _mail(address: str, name: str, subject: str, text: str, url: str = "") -> None:
    body = render_to_string("mail/verify.txt", {"name": name, "text": text, "url": url, "support": settings.SUPPORT_EMAIL})
    try:
        send_mail(f"UltraVerify: {subject}", body, None, [address])
    except Exception:   # noqa: BLE001 - the mail server, whatever it says
        log.exception("A mail about a check could not be sent")


def case_url(case: Case) -> str:
    return hosts.verify_url("case", case.public_id)


def _tell_case(case: Case, subject: str, text: str) -> None:
    """Whoever asked; for a confirmation looked at again, everybody who acts
    for the organisation, with what happens when nobody answers."""
    if case.purpose == Case.RENEWAL:
        if case.state == Case.APPLICANT:
            text += f"\n\nThe confirmation holds meanwhile. When nobody answers within {constants.LAPSE_DAYS} days, it ends."
        _tell_people(case.organisation, subject, text, case_url(case))
    else:
        tell(case.account, subject, text, case_url(case))


# --------------------------------------------------------- what is asked for

def _may_ask(user) -> None:
    if not enabled():
        raise Refused("UltraVerify is not switched on.")
    if not user.email_verified:
        raise Refused("Confirm your account's email address first: we write to it.")
    if Case.objects.filter(account=user.pk, state__in=Case.OPEN).count() >= constants.OPEN_CASES:
        raise Refused(f"This account has {constants.OPEN_CASES} open checks. Finish one first.")


def ask_for_organisation(user, *, kind: str, name: str, country: str, domain: str = "", vat_id: str = "", register: str = "", number: str = "",
                         position: str = "", how: str = "") -> Case:
    """An application. It says where the entry is, never where to write to."""
    _may_ask(user)
    if kind not in KINDS:
        raise Refused("Choose what kind of organisation it is.")
    name = " ".join(name.split())[:200]
    if not names.core(name):
        raise Refused("Give the organisation's name.")
    how = Representative.SELF if KINDS[kind].is_person else how if how in (Representative.REGISTER, Representative.AUTHORITY) else Representative.AUTHORITY
    with atomic():
        organisation = Organisation.objects.create(kind=kind, name=name, drawn=names.drawn(name)[:200], country=country.strip().upper()[:2],
                                                   domain=domains.clean(domain), vat_id=vies.clean(vat_id))
        case = Case.objects.create(purpose=Case.ORGANISATION, organisation=organisation, account=user.pk,
                                   said={"register": register.strip()[:200], "number": number.strip()[:80], "position": position.strip()[:120], "how": how})
        audit(user, "verify.ask", "verify_case", case.public_id, organisation=organisation.public_id, kind=kind)
        _settle(case)
    look_up_vat(organisation)
    return case


def ask_for_identity(user, way: str = Case.CALL, service: str = "") -> Case:
    """Anybody's own check: their name and how old they are. `service` is who
    wants to know, by its id at the account's sign-in: the page of the check
    leads back there."""
    _may_ask(user)
    way = Case.PICTURE if way == Case.PICTURE else Case.CALL
    held = checked(user.pk)
    if held is not None and not ends_soon(held) and held.at_least(Proof.SEEN if way == Case.PICTURE else Proof.MET):
        raise Refused("Your identity is checked already.")
    if way == Case.PICTURE and held is not None and held.at_least(Proof.MET):
        raise Refused("We have met you, and that is worth more than a picture. Ask for another video call.")
    waiting_one = Case.objects.filter(account=user.pk, purpose=Case.IDENTITY, state__in=Case.OPEN).first()
    if waiting_one is not None:
        if waiting_one.way == way or waiting_one.organisation_id:
            return waiting_one
        raise Refused("A check is open already, the other way. Take it back first, on its page.")
    with atomic():
        case = Case.objects.create(purpose=Case.IDENTITY, account=user.pk, said={"way": way, **({"service": service[:64]} if service else {})})
        audit(user, "verify.ask", "verify_case", case.public_id, kind="identity", way=way)
        return _settle(case)


def is_theirs(case: Case, account: int) -> bool:
    """Whose case it is: the one who asked - and when a confirmation is
    looked at again, everybody who acts for the organisation."""
    return case.account == account or (case.purpose == Case.RENEWAL and is_representative(account, case.organisation))


def _own(case: Case, user) -> Case:
    if not is_theirs(case, user.pk):
        raise Refused("This is not your case.")
    return _locked(case)


def take_back(case: Case, user) -> None:
    """The applicant does not want it any more."""
    with atomic():
        case = _own(case, user)
        if case.purpose == Case.RENEWAL:
            raise Refused("We look at the confirmation again. To end it, end it on the organisation's page.")
        _close(case, Case.LAPSED)
        audit(user, "verify.take_back", "verify_case", case.public_id)


def ask_for_call(case: Case, user, wish: str) -> Call:
    wish = " ".join((wish or "").split())[:500]
    if not wish:
        raise Refused("Say when it suits you: a few days and times.")
    with atomic():
        case = _own(case, user)
        if case.purpose == Case.RENEWAL or _identity_in(case) is not None:
            raise Refused("Your identity is checked already: no call is needed.")
        if case.way == Case.PICTURE:
            raise Refused("This check goes by a picture. Take it back and ask for a call instead, if you like that better.")
        if not seal.configured():
            raise Refused("Nobody can be checked at the moment. Try again in a few days.")
        case.calls.filter(state__in=(Call.ASKED, Call.SET)).update(state=Call.OVER, link="")
        call = Call.objects.create(case=case, wish=wish)
        audit(user, "verify.call_ask", "verify_case", case.public_id)
        _settle(case)
        return call


def enter_code(case: Case, user, code: str) -> Proof:
    """The code from the letter. What a wrong one counts stays counted."""
    with atomic():
        case = _own(case, user)
        answer = methods.get("letter").answer({"code": code}, organisation=case.organisation, case=case)
        proof = None
        if answer.ok:
            record = _record_of(case)
            if record is None or record.facts.get("address") != answer.facts["address"]:
                raise Refused("The address in the record changed since the letter went out. We send a new one.")
            proof = _prove(Proof.ADDRESS, "letter", answer, organisation=case.organisation, case=case)
        audit(user, "verify.code" if answer.ok else "verify.code_wrong", "verify_case", case.public_id)
        _settle(case)
    if proof is None:
        raise Refused(answer.text)
    return proof


def ask_for_letter(case: Case, user) -> None:
    """Another letter: the last one is dead, or did not come."""
    with atomic():
        case = _own(case, user)
        if case.about_a_person or _record_of(case) is None or case.letter_wanted:
            raise Refused("There is no letter to ask for: one is on our list, or we look the address up first.")
        if _address_proof(case.organisation, _record_of(case)) is not None:
            raise Refused("The address is proven already.")
        if case.letters.count() >= constants.LETTERS_PER_CASE:
            raise Refused(f"{constants.LETTERS_PER_CASE} letters went out for this case. Write to {settings.SUPPORT_EMAIL}.")
        last = letters.live(case)
        if last is not None and last.created > timezone.now() - dt.timedelta(days=constants.LETTER_AGAIN_DAYS):
            raise Refused(f"The letter went out on {timezone.localtime(last.created):%Y-%m-%d}. Give the post {constants.LETTER_AGAIN_DAYS} days.")
        letters.void(case)
        case.letter_wanted = True
        audit(user, "verify.letter_ask", "verify_case", case.public_id)
        _settle(case)


def send_paper(case: Case, user, upload) -> Evidence:
    with atomic():
        case = _own(case, user)
        if case.about_a_person:
            raise Refused("No paper is needed here: we meet you in a video call, and never ask for a picture of your document.")
        if case.purpose == Case.RENEWAL:
            raise Refused("No paper is needed here: nobody new asks to act for it.")
        if not seal.configured():
            raise Refused("No paper can be taken at the moment. Try again in a few days.")
        answer = methods.get("document").answer({"file": upload}, organisation=case.organisation, case=case)
        if answer.ok is False:
            raise Refused(answer.text)
        audit(user, "verify.paper", "verify_case", case.public_id, paper=answer.facts["paper"])
        _settle(case)
        return Evidence.objects.get(pk=answer.facts["paper"])


def send_picture(case: Case, user, upload) -> Evidence:
    """The picture of the document, prepared on the person's device. It takes
    the place of the one before, and answers a question about that one."""
    with atomic():
        case = _own(case, user)
        if case.way != Case.PICTURE:
            raise Refused("No picture is needed here: we meet you in a video call, and never ask for a picture of your document.")
        if _identity_in(case) is not None:
            raise Refused("Your identity is checked already.")
        if not seal.configured():
            raise Refused("No picture can be taken at the moment. Try again in a few days.")
        answer = methods.get("picture").take(upload, case)
        if answer.ok is False:
            raise Refused(answer.text)
        if todo(case).asked:
            Message.objects.create(case=case, kind=Message.ANSWER, account=user.pk, text="I sent another picture.")
        audit(user, "verify.picture", "verify_case", case.public_id, paper=answer.facts["paper"])
        _settle(case)
        return Evidence.objects.get(pk=answer.facts["paper"])


def remove_paper(case: Case, user, pk: int) -> None:
    with atomic():
        case = _own(case, user)
        papers.remove(case.evidence.filter(pk=pk))
        _settle(case)


def answer_question(case: Case, user, text: str) -> None:
    text = (text or "").strip()
    if not text:
        raise Refused("Write an answer.")
    with atomic():
        case = _own(case, user)
        if not todo(case).asked:
            raise Refused("Nothing was asked.")
        Message.objects.create(case=case, kind=Message.ANSWER, account=user.pk, text=text[:4000])
        audit(user, "verify.answer", "verify_case", case.public_id)
        _settle(case)


def reply(case: Case, user, text: str) -> None:
    """The one reply to a refusal, on the record. A second verifier decides."""
    text = (text or "").strip()
    if not text:
        raise Refused("Write what we should look at again.")
    with atomic():
        case = _locked(case, open_=False)
        if not is_theirs(case, user.pk) or not case.may_reply:
            raise Refused("There is no refusal here that could be answered.")
        Message.objects.create(case=case, kind=Message.REPLY, account=user.pk, text=text[:4000])
        now = timezone.now()
        case.replied_at, case.state, case.since, case.decided_at, case.decided_by = now, Case.OPERATOR, now, None, None
        case.save()
        audit(user, "verify.reply", "verify_case", case.public_id)


# ------------------------------------------------------ what can be looked up

def _prove(kind: str, method: str, answer: methods.Answer, *, organisation=None, account=None, case=None, by=None, text: str = "") -> Proof:
    """A proof, and the one of its kind before it over. `text` is what an
    operator noted beside it: sealed, because it can name people."""
    proof = Proof(kind=kind, method=method, organisation=organisation, account=account, case=case, facts=answer.facts, strength=answer.strength,
                  valid_until=answer.until, by=by.pk if by is not None else None)
    if answer.person is not None:
        proof.sealed = seal.seal("person " + proof.seal_id, json.dumps(answer.person).encode())
        proof.person_hash = seal.person_hash(people_of.full_name(answer.person), dt.date.fromisoformat(answer.person["birthday"]), answer.facts["country"])
    if text:
        proof.sealed = _seal_text("record " + proof.seal_id, text)
    before = Proof.objects.filter(kind=kind, organisation=organisation, account=account)
    if kind in Proof.PERSONAL:   # what was sealed of a person before is not kept beside the new one
        before.delete()
    else:
        before.filter(withdrawn_at__isnull=True).update(withdrawn_at=timezone.now(), withdrawn_why="replaced by a newer one", sealed="")
    proof.save()
    return proof


def _seal_text(belongs_to: str, text: str) -> str:
    try:
        return seal.seal(belongs_to, text.encode())
    except seal.SealError as error:
        raise Refused(f"{error}. What you noted can name people, so it is not kept unsealed.") from error


def _latest(organisation: Organisation, kind: str) -> Proof | None:
    """The proof nobody ended - one whose time is over among them: it is
    looked up again until there is an answer."""
    return organisation.proofs.filter(kind=kind, withdrawn_at__isnull=True).order_by("-id").first()


def _end_proof(proof: Proof | None, why: str, by=None) -> None:
    if proof is not None:
        Proof.objects.filter(pk=proof.pk, withdrawn_at__isnull=True).update(withdrawn_at=timezone.now(), withdrawn_why=why[:300], sealed="",
                                                                            withdrawn_by=by.pk if by is not None else None)


def look_up_vat(organisation: Organisation) -> methods.Answer | None:
    """VIES asked, outside any transaction: it can take a while. What it said
    is kept; only the right name makes a proof. None when there is no VAT id."""
    if not organisation.vat_id:
        return None
    answer = methods.get("vies").answer({}, organisation=organisation)
    with atomic():
        organisation = Organisation.objects.select_for_update().get(pk=organisation.pk)
        if answer.facts["vat_id"] != organisation.vat_id:   # changed meanwhile
            return None
        if answer.ok is None:
            if not organisation.vat_answer:
                organisation.vat_answer = answer.facts
                organisation.save(update_fields=["vat_answer"])
            return answer
        organisation.vat_answer = answer.facts
        organisation.save(update_fields=["vat_answer"])
        if answer.ok:
            _prove(Proof.VAT, "vies", answer, organisation=organisation)
        else:
            held = _latest(organisation, Proof.VAT)
            # An operator confirmed the name another way, and VIES still says
            # the same of it: that proof stands.
            if held is not None and not (held.method == "operator" and answer.facts["state"] == held.facts.get("state")):
                _end_proof(held, answer.text)
    return answer


def set_domain(organisation: Organisation, user, domain: str) -> str:
    """Another domain; the proof of the one before ends with it."""
    cleaned = domains.clean(domain)
    if domain.strip() and not cleaned:
        raise Refused("That is no domain: example.org")
    with atomic():
        organisation = Organisation.objects.select_for_update().get(pk=organisation.pk)
        _speaks_for(organisation, user)
        if cleaned != organisation.domain:
            organisation.domain = cleaned
            organisation.save(update_fields=["domain"])
            _end_proof(organisation.proof(Proof.DOMAIN), "another domain was named")
            audit(user, "verify.domain", "organisation", organisation.public_id)
    return cleaned


def _speaks_for(organisation: Organisation, user) -> None:
    """The one who applies for it, or who acts for it."""
    applies = organisation.cases.filter(account=user.pk, purpose=Case.ORGANISATION, state__in=Case.OPEN)
    if not (is_representative(user.pk, organisation) or applies.exists()):
        raise Refused("You do not act for this organisation.")


def check_domain(organisation: Organisation, user) -> str:
    """The file on the website, fetched now. Its words for the person."""
    _speaks_for(organisation, user)
    answer = methods.get("domain").answer({}, organisation=organisation)
    if not answer.ok:
        raise Refused(answer.text)
    with atomic():
        current = Organisation.objects.select_for_update().get(pk=organisation.pk)
        if current.domain != answer.facts["domain"]:
            raise Refused("The domain was changed meanwhile. Check it again.")
        proof = _prove(Proof.DOMAIN, "domain", answer, organisation=current)
        audit(user, "verify.domain_proven", "organisation", current.public_id, proof=proof.pk)
    return answer.text


# ------------------------------------------------------- the verifier's part

def record_entry(case: Case, operator, *, register: str, number: str, name: str, address: str, said: str = "", link: str = "") -> Proof:
    """What the official record says, read by an operator now. The address is
    the one that is written to from here on. The name is the organisation's
    at once in an application, and once it is confirmed when a confirmation
    is looked at again. Who may act was decided on the entry as it was: with
    another name or number that is decided anew."""
    register, number, name = " ".join(register.split())[:200], " ".join(number.split())[:80], " ".join(name.split())[:200]
    address = "\n".join(line for line in (" ".join(row.split()) for row in address.splitlines()) if line)[:500]
    if not register or not name or not address:
        raise Refused("Write down the register, the name and the address as the entry has them.")
    if case.about_a_person:
        raise Refused("There is no organisation to look up in this case.")
    with atomic():
        case = _undecided(case, operator)
        organisation = Organisation.objects.select_for_update().get(pk=case.organisation_id)
        before, applies = organisation.record, case.purpose == Case.ORGANISATION
        if not applies and organisation.kind_of.is_person and not names.same(organisation.name, name):
            raise Refused("A trader's entry with another name is somebody else's, or a new application. Refuse this one and say why.")
        proof = _prove(Proof.REGISTERED, "operator", methods.Answer(True, facts={
            "register": register, "number": number, "name": name, "address": address, "link": link[:500],
            "country": organisation.country}), organisation=organisation, case=case, by=operator, text=said.strip()[:4000])
        if before is None or before.facts.get("address") != address:
            # Another address: what was proven for the old one is worth nothing.
            letters.void(case)
            _end_proof(organisation.proof(Proof.ADDRESS), "the address in the record changed")
            case.letter_wanted = True
        if applies:
            if before is not None and any(names.plain(before.facts.get(key, "")) != names.plain(value) for key, value in (("name", name), ("register", register), ("number", number))):
                organisation.representatives.filter(ended_at__isnull=True).update(ended_at=timezone.now(), sealed="")
            _rename(organisation, name)
        case.first_by = case.first_at = None   # whoever agreed before agreed to another record
        case.organisation = organisation
        audit(operator, "verify.record", "verify_case", case.public_id, organisation=organisation.public_id, proof=proof.pk)
        _settle(case)
        return proof


def _rename(organisation: Organisation, name: str) -> None:
    if organisation.name != name:
        organisation.name, organisation.drawn = name, names.drawn(name)[:200]
        _compare_vat(organisation)
        organisation.save()


def _compare_vat(organisation: Organisation) -> None:
    """VIES's last answer held against a name that changed."""
    said = organisation.vat_answer
    if said.get("state") not in (vies.VALID, vies.OTHER):
        return
    same = names.same(said.get("name", ""), organisation.name)
    organisation.vat_answer = {**said, "state": vies.VALID if same else vies.OTHER}
    if same and organisation.proof(Proof.VAT) is None:
        _prove(Proof.VAT, "vies", methods.Answer(True, facts=organisation.vat_answer, until=months_from(timezone.localdate(), constants.VAT_MONTHS)),
               organisation=organisation)
    elif not same:
        _end_proof(organisation.proof(Proof.VAT), "it belongs to another name")


def accept_vat(case: Case, operator, note: str) -> Proof:
    """The VAT id is valid and VIES does not show it is theirs: an operator
    found out another way, and says how."""
    note = (note or "").strip()
    if not note:
        raise Refused("Say how you know that the VAT id is theirs.")
    with atomic():
        case = _undecided(case, operator)
        organisation = case.organisation
        if case.about_a_person or organisation.vat_answer.get("state") not in (vies.UNTOLD, vies.OTHER):
            raise Refused("There is nothing to decide about the VAT id.")
        proof = _prove(Proof.VAT, "operator", methods.Answer(True, facts=organisation.vat_answer, until=months_from(timezone.localdate(), constants.VAT_MONTHS)),
                       organisation=organisation, case=case, by=operator, text=note[:4000])
        audit(operator, "verify.vat", "verify_case", case.public_id, organisation=organisation.public_id, state=organisation.vat_answer["state"])
        _settle(case)
        return proof


def make_letter(case: Case, operator) -> tuple[Letter, str]:
    """The letter to print, to the address in the record and nowhere else,
    with its code. The code is shown this once."""
    with atomic():
        case = _undecided(case, operator)
        record = None if case.about_a_person else _record_of(case)
        if record is None:
            raise Refused("Look up the register entry first: the letter goes to the address in it.")
        if _address_proof(case.organisation, record) is not None:
            raise Refused("The address is proven already.")
        letter, code = letters.make(case, record.facts["address"], operator)
        case.letter_wanted = False
        audit(operator, "verify.letter", "verify_case", case.public_id, letter=letter.pk, record=record.pk)
        _settle(case)
        _tell_case(case, "a letter is on its way", f"We have sent a letter to the address of {case.organisation.name} in {record.facts['register']}. "
                   f"It holds a code. Enter it on the page of your check within {constants.LETTER_DAYS} days.")
        return letter, code


def set_call(case: Case, operator, at: dt.datetime, link: str) -> Call:
    if at <= timezone.now():
        raise Refused("The call is in the future.")
    if not link.startswith("https://"):
        raise Refused("The call's address begins with https://")
    with atomic():
        case = _undecided(case, operator)
        call = current_call(case)
        if call is None:
            raise Refused("No call is asked for.")
        call.state, call.at, call.link, call.by = Call.SET, at, link[:500], operator.pk
        call.save()
        audit(operator, "verify.call_set", "verify_case", case.public_id, at=at.isoformat(timespec="minutes"))
        _settle(case)
        _tell_case(case, "your video call", f"Your video call is on {timezone.localtime(at):%A, %d %B %Y, at %H:%M} UTC: {link}\n\n"
                   "Have your passport or identity card with you. We look at it together with you, and record nothing.")
        return call


def call_off(case: Case, operator) -> None:
    """Nobody came, or it has to be another day."""
    with atomic():
        case = _undecided(case, operator)
        call = current_call(case)
        if call is None:
            raise Refused("No call is set.")
        call.state, call.link = Call.OVER, ""
        call.save()
        audit(operator, "verify.call_off", "verify_case", case.public_id)
        _settle(case)
        _tell_case(case, "your video call did not take place", "Tell us on the page of your check when another time suits you.")


def record_call(case: Case, operator, *, before: str = "", **given) -> Proof:
    """The call was held: what the document said (methods/call.py). When the
    account was checked before and the document says something else now, the
    verifier says which it is (`before`): the same person, or another one -
    who then acts for nobody the first one acted for."""
    with atomic():
        case = _undecided(case, operator)
        if case.account is None or case.purpose == Case.RENEWAL:
            raise Refused("There is no person to check in this case.")
        call = current_call(case)
        if call is None or call.state != Call.SET:
            raise Refused("Set the call first: an identity is written down after one.")
        call.state, call.link = Call.HELD, ""
        call.save()
        return _write_down(case, operator, "call", before, given)


def record_picture(case: Case, operator, *, before: str = "", **given) -> Proof:
    """The picture was looked at: what the document on it says. The picture
    goes with it (`_close`)."""
    with atomic():
        case = _undecided(case, operator)
        if case.way != Case.PICTURE or not case.evidence.exists():
            raise Refused("There is no picture to look at in this case.")
        return _write_down(case, operator, "picture", before, given)


def _write_down(case: Case, operator, method: str, before: str, given: dict) -> Proof:
    """Who the person is, and how old: two proofs, because a service that
    asks for the age learns nothing of the name, and the age stays true when
    the document runs out."""
    answer = methods.get(method).answer(given, organisation=case.organisation, case=case)
    if not answer.ok:
        raise Refused(answer.text)
    held = Proof.objects.filter(kind=Proof.IDENTITY, account=case.account).order_by("-id").first()
    age_proof(case.account)   # as old as the birthday before says they are today: it goes now
    try:
        proof = _prove(Proof.IDENTITY, method, answer, account=case.account, case=case, by=operator)
    except seal.SealError as error:
        raise Refused(str(error)) from error
    if held is not None and held.person_hash != proof.person_hash and before not in (SAME, OTHER):
        raise Refused("This account was checked before, and that document had another name, birthday or country. Say whether this is the same person.")
    _prove_age(proof, answer, case=case, by=operator, same=held is not None and before != OTHER)
    if before == OTHER:
        Mark.objects.filter(account=case.account).delete()
        Proof.objects.filter(kind=Proof.PHONE, account=case.account).delete()
        told.ask_anew(case.account)   # the yes to telling a service was somebody else's
        for row in Representative.objects.filter(account=case.account, ended_at__isnull=True).select_related("organisation"):
            if row.organisation_id == case.organisation_id:   # it goes on, and who may act is decided for this person
                Representative.objects.filter(pk=row.pk).update(ended_at=timezone.now(), sealed="")
            else:
                _step_out(row, "another person uses the account that acted for it")
    elif held is not None and held.person_hash != proof.person_hash:
        told.ask_anew(case.account, ["verified_name"])   # they said yes to the name from before
    audit(operator, "verify.identity", "verify_case", case.public_id, account=case.account, proof=proof.pk, strength=proof.strength,
          **({"before": before} if before else {}))
    _identity_changed(case)
    told.look_again(case.account)
    _tell_case(case, "your identity is checked", "Your identity is checked. Your name and birthday are kept sealed, and no number of your document at all."
               + (" The picture is deleted." if method == "picture" else ""))
    return proof


def _prove_age(identity: Proof, answer: methods.Answer, *, case: Case | None, by, same: bool) -> None:
    """How old they are, without the birthday. What a stronger check said of
    the same person stays; one as strong, or stronger, takes its place also
    when it says less: the birthday from before was wrong."""
    over = people_of.old_enough(dt.date.fromisoformat(answer.person["birthday"]), timezone.localdate())
    held = age_proof(identity.account)
    if same and held is not None and held.facts["over"] >= over and not identity.at_least(held.strength):
        return
    _prove(Proof.AGE, identity.method, methods.Answer(True, facts={"over": over}, strength=identity.strength), account=identity.account, case=case, by=by)


def _identity_changed(case: Case) -> None:
    """Every open case of this person may have waited for it, and every
    confirmation looked at again that they act for."""
    acted = Representative.objects.filter(account=case.account, ended_at__isnull=True).values("organisation")
    for other in Case.objects.select_for_update().filter(Q(account=case.account) | Q(purpose=Case.RENEWAL, organisation__in=acted), state__in=Case.OPEN).order_by("pk"):
        _settle(other)
    case.refresh_from_db()


def _acts_seal(organisation: Organisation, account: int) -> str:
    return f"acts {organisation.public_id} {account}"


def decide_acting(case: Case, operator, basis: str, note: str) -> Representative:
    """The authority was looked at: this person may act for it."""
    note = (note or "").strip()
    with atomic():
        case = _undecided(case, operator)
        organisation = case.organisation
        if case.purpose != Case.ORGANISATION:
            raise Refused("Nobody asks to act for an organisation here.")
        if basis not in Representative.CHECKED or (basis == Representative.SELF) != organisation.kind_of.is_person:
            raise Refused("Say what shows that this person may act.")
        if not note:
            raise Refused("Write down what you saw: the entry, or the authority, its date and who signed it.")
        if basis == Representative.SELF and (organisation.record is None or identity_of(case.account) is None):
            raise Refused("The name in the record is compared with the name of the identity check: both come first.")
        if _representative(organisation, case.account) is not None:
            raise Refused("That is decided already.")
        row = Representative.objects.create(organisation=organisation, account=case.account, basis=basis, by=operator.pk,
                                            sealed=_seal_text(_acts_seal(organisation, case.account), note[:1000]))
        papers.remove(case.evidence.all())   # what was decided on is written down; the paper goes
        audit(operator, "verify.acts", "verify_case", case.public_id, organisation=organisation.public_id, account=case.account, basis=basis)
        _settle(case)
        return row


def ask(case: Case, operator, text: str) -> None:
    text = (text or "").strip()
    if not text:
        raise Refused("Write the question: the applicant reads it.")
    with atomic():
        case = _undecided(case, operator)
        Message.objects.create(case=case, kind=Message.ASK, account=operator.pk, text=text[:4000])
        audit(operator, "verify.question", "verify_case", case.public_id)
        _settle(case)
        _tell_case(case, "a question about your check", text)


def refuse(case: Case, operator, reason: str) -> Case:
    """Refused, with the reason. A refusal that was answered is decided by a
    second verifier, and then it is final."""
    reason = (reason or "").strip()
    if not reason:
        raise Refused("Say why: the applicant reads it, and may answer once.")
    with atomic():
        _verifier(operator, case)
        case = _locked(case)
        if case.replied and case.refused_by == operator.pk:
            raise Refused("You refused it before. A second verifier decides on the reply.")
        Message.objects.create(case=case, kind=Message.REFUSAL, account=operator.pk, text=reason[:4000])
        case.refused_by = operator.pk
        case.first_by = case.first_at = None   # after a reply it takes two again
        _close(case, Case.REFUSED, operator)
        if case.purpose == Case.RENEWAL:   # the organisation is not what its record says any more
            _end_proof(case.organisation.confirmed, reason, operator)
            _tell_people(case.organisation, "the confirmation is over", reason)
        audit(operator, "verify.refuse", "verify_case", case.public_id, final=case.replied_at is not None)
        _tell_case(case, "your check was refused", reason + ("" if case.replied_at else "\n\nYou may answer this once, on the page of your check. "
                                                            "Somebody else then decides."))
        return case


def resume(case: Case, operator, text: str = "") -> Case:
    """The reply to a refusal is right: the case goes on where it was."""
    with atomic():
        _verifier(operator, case)
        case = _locked(case)
        if not case.replied:
            raise Refused("There is no reply to decide on.")
        if case.refused_by == operator.pk:
            raise Refused("You refused it. A second verifier decides on the reply.")
        Message.objects.create(case=case, kind=Message.RESUMED, account=operator.pk, text=(text or "").strip()[:4000] or "We look at it again.")
        case.refused_by, case.letter_wanted = None, letters.live(case) is None
        audit(operator, "verify.resume", "verify_case", case.public_id)
        _settle(case)
        _tell_case(case, "your check goes on", (text or "").strip() or "Your reply was right: we look at it again.")
        return case


def twin(organisation: Organisation) -> Organisation | None:
    """Another confirmed organisation with the same entry in the same register."""
    record = organisation.record
    if record is None or not record.facts.get("number"):
        return None
    wanted = [names.plain(record.facts[key]) for key in ("register", "number", "country")]
    for other in Proof.objects.valid().filter(kind=Proof.REGISTERED, organisation__in=Organisation.objects.confirmed()).exclude(
            organisation=organisation).select_related("organisation").iterator():
        if [names.plain(other.facts.get(key, "")) for key in ("register", "number", "country")] == wanted:
            return other.organisation
    return None


def confirm(case: Case, operator) -> Case:
    """The organisation is confirmed - when every question is answered, and
    for the kinds that need two operators by the second of them. The case
    says which it was: it is confirmed, or it waits for the second."""
    with atomic():
        case = _undecided(case, operator)
        if case.about_a_person:
            raise Refused("A person's check is over with the call.")
        organisation = Organisation.objects.select_for_update().get(pk=case.organisation_id)
        still = open_questions(case)
        if still:
            raise Refused("Not every question is answered: " + " ".join(question.text for question in still))
        other = twin(organisation)
        if other is not None:
            raise Refused(f"This entry is confirmed already, as {other.public_id}. Whoever acts for it adds this person there.")
        if organisation.kind_of.two_operators:
            if case.first_by is None:
                case.first_by, case.first_at = operator.pk, timezone.now()
                audit(operator, "verify.confirm_first", "verify_case", case.public_id, organisation=organisation.public_id)
                return _settle(case)
            if case.first_by == operator.pk:
                raise Refused(f"A {organisation.kind_of.name.lower()} needs two operators, and you are the first. Another one confirms it.")
        before = organisation.confirmed
        record = organisation.record
        _rename(organisation, record.facts["name"])
        today = timezone.localdate()
        _prove(Proof.CONFIRMED, "operator", methods.Answer(True, facts={
            "since": before.facts.get("since") if before is not None else today.isoformat(), "record": record.pk,
            "operators": [by for by in (case.first_by, operator.pk) if by is not None]},
            until=months_from(today, constants.CONFIRMED_MONTHS)), organisation=organisation, case=case, by=operator)
        _close(case, Case.CONFIRMED, operator)
        audit(operator, "verify.confirm", "verify_case", case.public_id, organisation=organisation.public_id, first=case.first_by)
        _tell_people(organisation, f"{organisation.name} is confirmed",
                     f"{organisation.name} is confirmed until {months_from(today, constants.CONFIRMED_MONTHS):%d %B %Y}. Its public page says what was checked.",
                     hosts.verify_url("organisation", organisation.public_id))
        return case


def _tell_people(organisation: Organisation, subject: str, text: str, url: str = "") -> None:
    for account in set(organisation.representatives.filter(ended_at__isnull=True).values_list("account", flat=True)):
        tell(account, subject, text, url or hosts.verify_url("manage", organisation.public_id))


def withdraw(organisation: Organisation, operator, reason: str) -> None:
    """A confirmation taken back by a verifier, with the reason. A case that
    looks at it again is over with it: it would bring it back with one click."""
    reason = (reason or "").strip()
    if not reason:
        raise Refused("Say why: the organisation reads it.")
    with atomic():
        _verifier(operator, organisation=organisation)
        again = list(organisation.cases.select_for_update().filter(purpose=Case.RENEWAL, state__in=Case.OPEN).order_by("pk"))
        proof = organisation.confirmed
        if proof is None:
            raise Refused("It is not confirmed.")
        _end_proof(proof, reason, operator)
        for case in again:
            _close(case, Case.LAPSED, operator)
        audit(operator, "verify.withdraw", "organisation", organisation.public_id)
        _tell_people(organisation, "the confirmation is taken back", f"The confirmation of {organisation.name} is taken back: {reason}\n\n"
                     f"If that is wrong, write to {settings.SUPPORT_EMAIL}.")


# ------------------------------------------------------------ what is sealed

def open_person(case: Case, operator, proof: Proof) -> dict | None:
    """The name and the birthday of a checked person, for an open case that is
    about them. None when it does not open with the key there is."""
    with atomic():
        _verifier(operator, case)
        case = _locked(case)
        if proof.kind != Proof.IDENTITY or proof.account is None or proof.account != case.account:
            raise Refused("That person is not in this case.")
        audit(operator, "verify.open", "verify_case", case.public_id, proof=proof.pk, account=proof.account)
    if not seal.configured():
        raise Refused("UltraVerify has no key (ULTRASTORE_PORTAL_VERIFY_KEY): nothing can be sealed or opened")
    person = opened_person(proof)
    return {**person, "name": people_of.full_name(person)} if person is not None else None


def open_notes(case: Case, operator) -> dict:
    """What an operator noted about people beside the entry, the VAT id and
    the decision who may act, for an open case: {"record", "vat", "acts"},
    each "" when there is none or it does not open with the key there is."""
    with atomic():
        _verifier(operator, case)
        case = _locked(case)
        if case.organisation is None:
            raise Refused("There is no organisation in this case.")
        audit(operator, "verify.open_notes", "verify_case", case.public_id, organisation=case.organisation.public_id)
    record, vat = case.organisation.record, case.organisation.proof(Proof.VAT)
    acting = _representative(case.organisation, case.account) if case.account else None
    try:
        opened = {"record": seal.unseal("record " + record.seal_id, record.sealed) if record is not None else None,
                  "vat": seal.unseal("record " + vat.seal_id, vat.sealed) if vat is not None else None,
                  "acts": seal.unseal(_acts_seal(case.organisation, case.account), acting.sealed) if acting is not None else None}
    except seal.SealError as error:
        raise Refused(str(error)) from error
    return {what: (said or b"").decode() for what, said in opened.items()}


def _forget_notes(user) -> None:
    """What operators noted when they looked at this person's authority can
    name them: it goes with their identity check. Nobody looked at anything
    for somebody a representative added - what is noted there is about others."""
    theirs = Representative.objects.filter(account=user.pk)
    organisations = {*theirs.filter(basis__in=Representative.CHECKED).values_list("organisation_id", flat=True),
                     *Case.objects.filter(account=user.pk, purpose=Case.ORGANISATION).values_list("organisation_id", flat=True)}
    Proof.objects.filter(kind__in=(Proof.REGISTERED, Proof.VAT), organisation__in=organisations).update(sealed="")
    theirs.update(sealed="")


def open_paper(case: Case, operator, pk: int) -> tuple[Evidence, bytes | None]:
    with atomic():
        _verifier(operator, case)
        case = _locked(case)
        row = case.evidence.filter(pk=pk).first()
        if row is None:
            raise Refused("That paper is gone.")
        audit(operator, "verify.open_paper", "verify_case", case.public_id, paper=row.pk)
    try:
        return row, papers.look(row)
    except seal.SealError as error:
        raise Refused(str(error)) from error


# ------------------------------------------------- what an operator is shown

def same_person(proof: Proof) -> list[int]:
    """Other accounts whose check says the same name, birthday and country.
    Shown, not refused: there are twins, and people with two accounts."""
    if not proof.person_hash:
        return []
    return sorted(set(Proof.objects.filter(kind=Proof.IDENTITY, person_hash=proof.person_hash).exclude(account=proof.account).values_list("account", flat=True)))


def similar(organisation: Organisation) -> list[tuple[Organisation, str]]:
    """Confirmed organisations this one could be taken for."""
    out = []
    for other in Organisation.objects.confirmed().exclude(pk=organisation.pk).iterator():
        if other.drawn == organisation.drawn or names.close(other.drawn, organisation.drawn):
            out.append((other, "the same name" if names.same(other.name, organisation.name) else "a name that looks like it"))
        elif organisation.domain and other.domain == organisation.domain:
            out.append((other, "the same domain"))
    return out[:10]


# ---------------------------------------------------- who acts for a confirmed one

def invite(organisation: Organisation, user, email: str) -> Invitation:
    """A representative whose own authority an operator looked at adds
    somebody. They need their identity checked too."""
    with atomic():
        organisation = Organisation.objects.select_for_update().get(pk=organisation.pk)
        mine = _representative(organisation, user.pk)
        if mine is None or mine.basis not in Representative.CHECKED or organisation.confirmed is None:
            raise Refused("Only somebody whose authority we checked adds people, once the organisation is confirmed.")
        organisation.invitations.filter(email__iexact=email).delete()
        if organisation.invitations.count() >= 20:
            raise Refused("Twenty invitations wait for an answer. Take one back first.")
        row = Invitation.objects.create(organisation=organisation, email=email.strip().lower(), by=user.pk)
        audit(user, "verify.invite", "organisation", organisation.public_id, invitation=row.pk)
        url = hosts.verify_url("join", row.token)
        text = (f"{user.display_name} asks you to act for {organisation.name} at UltraVerify. Sign in with your ULTRA OS account to accept; "
                f"your identity is then checked in a video call. The link is good for {constants.INVITATION_DAYS} days.")
        transaction.on_commit(lambda: _mail(row.email, "", f"you are asked to act for {organisation.name}", text, url))
        return row


def take_back_invitation(organisation: Organisation, user, pk: int) -> None:
    with atomic():
        mine = _representative(organisation, user.pk)
        if mine is None or mine.basis not in Representative.CHECKED:
            raise Refused("Only somebody whose authority we checked takes invitations back.")
        if organisation.invitations.filter(pk=pk).delete()[0]:
            audit(user, "verify.invite_end", "organisation", organisation.public_id, invitation=pk)


def invitation(token: str) -> Invitation | None:
    """An invitation that is good today: in its days, to an organisation that
    is confirmed, from somebody who still adds people."""
    since = timezone.now() - dt.timedelta(days=constants.INVITATION_DAYS)
    row = Invitation.objects.select_related("organisation").filter(token=token, created__gt=since).first()
    if row is None or row.organisation.confirmed is None:
        return None
    by = _representative(row.organisation, row.by)
    return row if by is not None and by.basis in Representative.CHECKED else None


def join(row: Invitation, user) -> Case | None:
    """The invitation accepted, by the account with the address it went to -
    whoever else has the link does nothing with it. A person whose identity
    is checked acts at once (None); anybody else gets the case that checks it."""
    if not user.email_verified:
        raise Refused("Confirm your account's email address first.")
    with atomic():
        Invitation.objects.select_for_update().filter(pk=row.pk).first()
        row = invitation(row.token)
        if row is None:
            raise Refused("This invitation is not good any more. Ask whoever sent it for a new one.")
        if user.email.strip().lower() != row.email.lower():
            raise Refused(f"This invitation went to another address than your account's. Ask for one to {user.email}, or sign in with the other account.")
        organisation, by = row.organisation, row.by
        if is_representative(user.pk, organisation):
            raise Refused(f"You act for {organisation.name} already.")
        row.delete()   # and with it the address
        case = Case.objects.create(purpose=Case.IDENTITY, organisation=organisation, account=user.pk, said={"invited_by": by})
        audit(user, "verify.join", "organisation", organisation.public_id, case=case.public_id, invited_by=by)
        _settle(case)
        return case if case.is_open else None


def _appoint(case: Case) -> None:
    """Whoever was invited is identified now: they act - if whoever invited
    them still does."""
    organisation, by = case.organisation, case.said.get("invited_by")
    if is_representative(by, organisation) and not is_representative(case.account, organisation):
        Representative.objects.create(organisation=organisation, account=case.account, basis=Representative.APPOINTED, by=by)
        _close(case, Case.CONFIRMED)
        user = get_user_model().objects.filter(pk=case.account).first()
        tell(by, f"somebody acts for {organisation.name} now", f"You invited {user.email if user is not None else 'somebody'}. Their identity is checked, and they act for it as well. "
             "If that is not whom you meant, take them off.", hosts.verify_url("manage", organisation.public_id))
    else:
        _close(case, Case.LAPSED)
        tell(case.account, f"you do not act for {organisation.name}", "Your identity is checked, and whoever invited you does not act for it any more. Ask for a new invitation.")


def end_representative(organisation: Organisation, user, account: int) -> None:
    """A representative steps down, or is taken off by one an operator checked."""
    with atomic():
        organisation = Organisation.objects.select_for_update().get(pk=organisation.pk)
        mine, theirs = _representative(organisation, user.pk), _representative(organisation, account)
        if mine is None or theirs is None or (account != user.pk and mine.basis not in Representative.CHECKED):
            raise Refused("Only somebody whose authority we checked takes people off.")
        if theirs.basis in Representative.CHECKED and not organisation.representatives.filter(
                ended_at__isnull=True, basis__in=Representative.CHECKED).exclude(account=account).exists():
            raise Refused("Nobody else's authority was checked: the organisation would be left with nobody. End its confirmation instead.")
        theirs.ended_at = timezone.now()
        theirs.save(update_fields=["ended_at"])
        audit(user, "verify.represent_end", "organisation", organisation.public_id, account=account)


def leave(organisation: Organisation, user) -> None:
    """The organisation ends its confirmation itself."""
    with atomic():
        _hold(user, [organisation.pk])
        mine = _representative(organisation, user.pk)
        if mine is None or mine.basis not in Representative.CHECKED:
            raise Refused("Only somebody whose authority we checked ends it.")
        _end(organisation, "the organisation ended it", user)
        audit(user, "verify.leave", "organisation", organisation.public_id)


def _end(organisation: Organisation, why: str, by=None) -> None:
    for proof in organisation.proofs.valid():
        if proof.kind != Proof.REGISTERED:   # the entry is public, and what shows what was checked
            _end_proof(proof, why, by)
    for case in organisation.cases.filter(state__in=Case.OPEN):
        _close(case, Case.LAPSED)
    organisation.invitations.all().delete()
    organisation.representatives.filter(ended_at__isnull=True).update(ended_at=timezone.now())


def withdraw_identity(user) -> None:
    """The person takes their identity check back: the name is gone, and with
    it goes what rested on it."""
    with atomic():
        _hold(user, _acted_for(user))
        age_proof(user.pk)   # as old as they are today: the birthday goes, and their age stays said
        Proof.objects.filter(account=user.pk, kind=Proof.IDENTITY).delete()
        Mark.objects.filter(account=user.pk).delete()
        for row in Representative.objects.filter(account=user.pk, ended_at__isnull=True).select_related("organisation"):
            _step_out(row, "nobody whose identity is checked acts for it any more")
        _forget_notes(user)
        for case in Case.objects.select_for_update().filter(account=user.pk, state__in=Case.OPEN):
            _settle(case)
        told.ask_anew(user.pk, ["verified_name", "organisations"])   # another check, another yes
        told.look_again(user.pk)
        audit(user, "verify.identity_withdraw", "account", str(user.pk))


def _step_out(row: Representative, why: str) -> None:
    """A representative is gone. Without one whose authority was checked
    nobody can add another: the confirmation ends."""
    row.ended_at = timezone.now()
    row.save(update_fields=["ended_at"])
    organisation = row.organisation
    if not organisation.representatives.filter(ended_at__isnull=True, basis__in=Representative.CHECKED).exists():
        _tell_people(organisation, "the confirmation is over", f"The confirmation of {organisation.name} ended: {why}.")
        _end(organisation, why)


# --------------------------------------------------- what other modules ask

def acts_for(account: int | None) -> list[dict]:
    """The confirmed organisations this account may act for."""
    if account is None or not enabled():
        return []
    rows = Organisation.objects.confirmed().filter(representatives__account=account, representatives__ended_at__isnull=True).distinct()
    return [mark for mark in (public(row) for row in rows) if mark is not None]


def may_act(account: int | None, public_id: str) -> bool:
    return account is not None and enabled() and Organisation.objects.confirmed().filter(
        public_id=public_id, representatives__account=account, representatives__ended_at__isnull=True).exists()


def identified(account: int | None) -> bool:
    return enabled() and identity_of(account) is not None


def running(account: int) -> int:
    """The open checks of an account."""
    return Case.objects.filter(account=account, state__in=Case.OPEN).count()


def public(organisation: Organisation) -> dict | None:
    """What everybody may know of a confirmed organisation, and nothing of
    any other: the entry it was confirmed with, not one that was read since
    and is not decided on. No address: a trader's is often their home."""
    proof = organisation.confirmed
    if proof is None:
        return None
    record, domain, vat = organisation.proofs.get(pk=proof.facts["record"]), organisation.proof(Proof.DOMAIN), organisation.proof(Proof.VAT)
    checked = [f"It is in its register: {record.facts['register']} {record.facts['number']}".strip() + f". An operator read the entry on {timezone.localtime(record.at):%d %B %Y}.",
               "A letter to the address in that entry reached it.",
               "Whoever acts for it here may do so, and we met them with their identity document.",
               f"The website {domains.shown(domain.facts['domain'])} is its own." if domain else "",
               "Its VAT id is valid and belongs to it." if vat else "",
               "Two operators confirmed it independently of each other." if organisation.kind_of.two_operators else ""]
    return {
        "id": organisation.public_id, "name": record.facts["name"], "kind": organisation.kind, "kind_name": organisation.kind_of.name, "mark": organisation.kind_of.mark,
        "country": organisation.country, "country_name": organisation.country_name, "register": record.facts["register"],
        "number": record.facts["number"], "domain": domains.shown(domain.facts["domain"]) if domain else "",
        "since": proof.facts["since"], "until": proof.valid_until.isoformat(), "url": hosts.verify_url("organisation", organisation.public_id),
        "checked": [line for line in checked if line]}


def mark(public_id: str) -> dict | None:
    """The same, by the id: None for one that is not confirmed today."""
    if not public_id or not enabled():
        return None
    organisation = Organisation.objects.filter(public_id=public_id).first()
    return public(organisation) if organisation is not None else None


# ----------------------------------------------------------- the account ends

def account_closed(user) -> None:
    """Nothing goes on for an account that is closed; what is proven stays,
    and is there when it comes back. Its mark is not shown meanwhile."""
    with atomic():
        for case in Case.objects.select_for_update().filter(account=user.pk, state__in=Case.OPEN):
            _close(case, Case.LAPSED)


def account_erased(user) -> None:
    """No proof, no sealed field, no paper and no case is left of the
    account. An organisation that *is* the person goes with it - not one the
    person only helped - and so does one that was never confirmed; another
    one stays when somebody still acts for it, and is not confirmed any more
    when nobody does."""
    with atomic():
        _hold(user, _acted_for(user))
        for row in Representative.objects.filter(account=user.pk, ended_at__isnull=True).select_related("organisation"):
            _step_out(row, "nobody acts for it any more")
        _forget_notes(user)
        touched = Organisation.objects.filter(pk__in=[
            *Case.objects.filter(account=user.pk, organisation__isnull=False).values_list("organisation_id", flat=True),
            *Representative.objects.filter(account=user.pk).values_list("organisation_id", flat=True)])
        for organisation in touched:
            ever = organisation.proofs.filter(kind=Proof.CONFIRMED).exists()
            others = organisation.representatives.exclude(account=user.pk).exists() or organisation.cases.exclude(account=user.pk).filter(account__isnull=False).exists()
            themselves = organisation.kind_of.is_person and (organisation.representatives.filter(account=user.pk, basis=Representative.SELF).exists()
                                                             or organisation.cases.filter(account=user.pk, purpose=Case.ORGANISATION).exists())
            if themselves or not (ever or others):
                papers.remove(Evidence.objects.filter(case__organisation=organisation))
                organisation.delete()
        papers.remove(Evidence.objects.filter(case__account=user.pk))
        Case.objects.filter(account=user.pk).delete()   # with its letters, calls and messages
        for table in (Proof, Representative, PhoneCode, Mark, Disclosure):
            table.objects.filter(account=user.pk).delete()
        Invitation.objects.filter(Q(by=user.pk) | Q(email__iexact=user.email)).delete()
        # What they wrote where a confirmation is looked at again: that case is the organisation's.
        Message.objects.filter(account=user.pk, kind__in=(Message.ANSWER, Message.REPLY)).update(account=None, text="Deleted with the account that wrote it.")


# ---------------------------------------------------------- the daily round

def _look_again(organisation: Organisation, why: str) -> bool:
    """A case for the operators about an organisation that is confirmed."""
    if organisation.cases.filter(purpose=Case.RENEWAL, state__in=Case.OPEN).exists():
        return False
    case = Case.objects.create(purpose=Case.RENEWAL, organisation=organisation, note=why[:300], letter_wanted=True)
    audit(None, "verify.look_again", "organisation", organisation.public_id, case=case.public_id, why=why)
    _settle(case)
    if "identity" in todo(case).applicant:
        _tell_people(organisation, "your identity check", f"We look at the confirmation of {organisation.name} again, and nobody whose authority we checked has an "
                     "identity check that still holds. Ask for a new one: a video call with your new document.", hosts.verify_url("home"))
    return True


def maintain() -> dict:
    """What time brings: papers and pictures deleted - and looked for, whether
    any is left that should not be - cases lapsed, VAT ids and domains looked
    up again, confirmations that end soon put before an operator, and what was
    said to whom forgotten after its months."""
    now, today = timezone.now(), timezone.localdate()
    done = {"papers": 0, "left": 0, "lapsed": 0, "looked_up": 0, "ended": 0, "renewals": 0}
    if not enabled():   # nobody decides now, and a picture's days go on
        with atomic():
            done["papers"] = papers.remove(Evidence.objects.filter(created__lt=now - dt.timedelta(days=constants.EVIDENCE_DAYS)))
        return {**done, "left": _prove_gone()}
    with atomic():
        old = Evidence.objects.filter(created__lt=now - dt.timedelta(days=constants.EVIDENCE_DAYS))
        cases = set(old.values_list("case_id", flat=True))
        done["papers"] = papers.remove(old)
        for case in Case.objects.select_for_update().filter(pk__in=cases, state__in=Case.OPEN):
            what = "picture" if case.about_a_person else "paper"
            _tell_case(case, f"your {what} was deleted", f"We delete a {what} after {constants.EVIDENCE_DAYS} days, decided on or not. "
                       "We had not decided yet. Please send it again; we are sorry for the trouble.")
        Invitation.objects.filter(created__lt=now - dt.timedelta(days=constants.INVITATION_DAYS)).delete()
        for case in Case.objects.select_for_update().filter(state__in=Case.OPEN):
            _settle(case)   # a letter ran out, a call is over: it waits for somebody else now
            if case.state == Case.APPLICANT and case.since < now - dt.timedelta(days=constants.LAPSE_DAYS):
                _close(case, Case.LAPSED)
                audit(None, "verify.lapse", "verify_case", case.public_id)
                if case.purpose == Case.RENEWAL:   # a question is open, and nobody answers: it is not confirmed
                    _end_proof(case.organisation.confirmed, f"nobody answered for {constants.LAPSE_DAYS} days")
                    _tell_people(case.organisation, "the confirmation is over", f"We looked at the confirmation of {case.organisation.name} again and waited "
                                 f"{constants.LAPSE_DAYS} days for an answer. It is not confirmed any more. You can apply again at any time.")
                else:
                    _tell_case(case, "your check has lapsed", f"We waited {constants.LAPSE_DAYS} days for an answer. You can start again at any time.")
                done["lapsed"] += 1
        for proof in Proof.objects.valid().filter(kind=Proof.IDENTITY, valid_until__lte=today + dt.timedelta(days=constants.RENEW_BEFORE_DAYS)):
            if not proof.facts.get("told"):
                Proof.objects.filter(pk=proof.pk).update(facts={**proof.facts, "told": today.isoformat()})
                tell(proof.account, "your identity check ends soon", f"Your identity was checked until {proof.valid_until:%d %B %Y}, the day your document ends. "
                     "Your age stays proven. Ask for a new check with your new document when something needs your name.", hosts.verify_url("home"))
        PhoneCode.objects.filter(sent__lt=now - dt.timedelta(days=constants.TEXT_DAYS + 1)).delete()
        told.forget_old()
    done["left"] = _prove_gone()
    soon = today + dt.timedelta(days=constants.LOOK_AGAIN_DAYS)
    ending = Proof.objects.filter(kind__in=(Proof.VAT, Proof.DOMAIN), withdrawn_at__isnull=True, valid_until__lte=soon)
    for organisation in Organisation.objects.confirmed().filter(pk__in=ending.values("organisation")):
        done["looked_up"] += 1
        done["ended"] += _again(organisation, soon)
    # VIES did not answer when somebody applied: asked again until it does.
    for organisation in Organisation.objects.filter(cases__state__in=Case.OPEN).exclude(vat_id="").distinct():
        if organisation.vat_answer.get("state", vies.NONE) == vies.NONE:
            look_up_vat(organisation)
            done["looked_up"] += 1
    with atomic():
        ending = Proof.objects.valid().filter(kind=Proof.CONFIRMED, valid_until__lte=today + dt.timedelta(days=constants.RENEW_BEFORE_DAYS))
        for proof in ending.select_related("organisation"):
            done["renewals"] += _look_again(proof.organisation, f"The confirmation ends on {proof.valid_until:%Y-%m-%d}.")
    return done


def papers_there() -> bool:
    """Whether a paper or a picture is kept: then there is something to do
    every day, also while UltraVerify is off."""
    return Evidence.objects.exists() or bool(papers.unnamed())


def left_over() -> list[str]:
    """Papers and pictures that should be gone and are not, by their files'
    names: of a case that is decided, past their days, or on the disk with no
    row that names them. Nothing of this kind is anywhere else."""
    old = timezone.now() - dt.timedelta(days=constants.EVIDENCE_DAYS)
    rows = Evidence.objects.filter(Q(created__lt=old) | ~Q(case__state__in=Case.OPEN)).values_list("file_id", flat=True)
    return sorted({*rows, *(path.name for path in papers.unnamed())})


def _prove_gone() -> int:
    """The daily proof that nothing is left of what was decided on, or is
    older than its days: what should be gone is looked for, in the table and
    on the disk, deleted once more, and looked for again. The audit log says
    of how many cases, every day; what cannot be deleted is an error, on the
    operators' page until it is (`missing`)."""
    for path in papers.unnamed():
        with suppress(OSError):
            path.unlink(missing_ok=True)
    left = left_over()
    decided = Case.objects.exclude(state__in=Case.OPEN).count()
    audit(None, "verify.papers_gone", "verify", "papers", decided=decided, waiting=Evidence.objects.count(), left=len(left))
    if left:
        log.error("%d paper(s) or picture(s) sent to UltraVerify should be deleted and are not: %s", len(left), ", ".join(left[:20]))
    return len(left)


def _again(organisation: Organisation, soon: dt.date) -> int:
    """The VAT id and the domain of one organisation, looked up again. No
    answer changes nothing: it is tried again tomorrow, and what is past its
    day is not shown until there is one."""
    ended = 0
    held = _latest(organisation, Proof.VAT)
    if held is not None and held.valid_until <= soon:
        answer = look_up_vat(organisation)
        with atomic():
            still = _latest(organisation, Proof.VAT)
            if answer is None or answer.ok is None:
                pass
            elif still is None:
                ended += 1
                _tell_people(organisation, "your VAT id", answer.text)
                _look_again(organisation, "The VAT id is not valid for this name any more.")
            elif still.pk == held.pk:
                # VIES says what it said when an operator found out whose it is.
                Proof.objects.filter(pk=held.pk).update(valid_until=months_from(timezone.localdate(), constants.VAT_MONTHS))
    held = _latest(organisation, Proof.DOMAIN)
    if held is not None and held.valid_until <= soon:
        answer = methods.get("domain").again(organisation)
        with atomic():
            if answer.ok:
                _prove(Proof.DOMAIN, "domain", answer, organisation=organisation)
            elif answer.ok is False:
                ended += 1
                _end_proof(held, answer.text)
                _tell_people(organisation, "your domain", f"{answer.text} The domain is not on your public page any more. Put the file back and check it again.")
    return ended


# ------------------------------------------------------- what the operators see

def waiting():
    """The cases an operator can do something about, the longest waiting first."""
    return Case.objects.filter(state=Case.OPERATOR).select_related("organisation").order_by("since", "id")


def waiting_count() -> int:
    return waiting().count() if enabled() else 0


def verifiers() -> dict:
    """Who can decide: with only one, nothing that needs two gets confirmed."""
    users = [user for user in get_user_model().objects.filter(is_staff=True, is_active=True) if allowed(user.role, PERMISSION)]
    ready = [user for user in users if two_factor.is_on(user)]
    return {"all": len(users), "ready": len(ready)}


def missing() -> list[str]:
    """What is switched on without what belongs to it."""
    if not enabled():
        return []
    out = [] if seal.configured() else ["UltraVerify is on and has no key (ULTRASTORE_PORTAL_VERIFY_KEY): no person can be checked and no paper sent."]
    who = verifiers()
    if not who["ready"]:
        out.append("UltraVerify is on and nobody can decide: an operator needs the role verifier and two-factor sign-in."
                   + (f" {who['all']} have the role and not the second factor." if who["all"] else ""))
    elif who["ready"] < 2:
        out.append("UltraVerify has one verifier: universities and public authorities need two, and so does the answer to a refusal.")
    if not (settings.SELLER_NAME and settings.SELLER_ADDRESS):
        out.append("UltraVerify's letters have no sender: set ULTRASTORE_PORTAL_SELLER_NAME and _SELLER_ADDRESS.")
    left = left_over()
    if left:
        out.append(f"{len(left)} paper(s) or picture(s) should be deleted and are still in {settings.VERIFY_DIR}. Is the folder the service's own? The log names them.")
    return out
