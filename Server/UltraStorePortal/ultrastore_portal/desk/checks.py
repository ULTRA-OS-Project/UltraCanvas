"""UltraVerify's checks on the desk: the cases that wait, one case with what
is decided in it, and the confirmed organisations. What the operator's pages
do (web/operator_verify.py), through the same functions and the same forms.

The verifiers' alone: neither an admin nor an auditor opens this. A person's
name, a birthday and what was noted about people are never in a sheet. They
are opened by an act, shown that one time, and the opening is in the audit
log. So are the papers, which are handed out by a call that writes it down.
"""

from __future__ import annotations


from django.conf import settings
from django.contrib.auth import get_user_model
from django.http import HttpResponse

from ..verify import constants, letter_text, services
from ..verify.methods import domain as domains
from ..verify.methods import vies
from ..verify.models import Call, Case, Evidence, Organisation, Proof, Representative
from ..web import verify_forms as forms
from .sheets import CHOICE, DAY, LINE, LINES, TICK, TIME, Act, Asked, Done, Field, Kind, Label, Listing, Refused, Row, Sheet, badge, facts, files, kind, link, notes, opens, several, table
from .store import past

DECIDE = "verify.decide"
TONES = {"operator": "wait", "applicant": "info", "confirmed": "good", "refused": "bad"}
SEALED = Label("Sealed: it is opened below, and the opening is in the audit log.")
CLOSED = Label("It does not open: it was sealed with another key.")
TEXT = Field("text", Label("Text"), LINES, required=True)


def checked(form) -> dict:
    """What the page's own form makes of it: the rules are written once."""
    if form.is_valid():
        return form.cleaned_data
    name, errors = next(iter(form.errors.items()))
    label = form.fields[name].label or name.replace("_", " ").capitalize() if name in form.fields else ""
    raise Refused(f"{label}: {errors[0]}" if label else str(errors[0]))


def title_of(case: Case):
    return case.organisation.name if case.organisation else Label("A person's identity")


def state_of(case: Case) -> dict:
    return badge(Label(case.get_state_display()), TONES.get(case.state, ""))


def about(case: Case):
    return Label(case.get_purpose_display()) if case.about_a_person else Label(case.organisation.kind_of.name)


def _account(pk: int | None):
    return get_user_model().objects.filter(pk=pk).first() if pk else None


@kind
class CaseKind(Kind):
    kind, area, name = "verify", "verify", Label("Checks")
    filters = (("operator", Label("Waiting for an operator")), ("applicant", Label("Waiting for the applicant")), ("decided", Label("Decided")))

    def on(self):
        return settings.VERIFY

    def listing(self, user, state, words_, offset, limit):
        cases = Case.objects.select_related("organisation")
        found = services.waiting() if state == "operator" else cases.filter(state=Case.APPLICANT).order_by("since", "id") if state == "applicant" else cases.exclude(state__in=Case.OPEN).order_by("-since", "-id")
        blocks, why_not = [], services.why_not(user)
        if services.missing():
            blocks.append(notes("", services.missing(), "bad"))
        if why_not:
            blocks.append(notes(Label("You read this and decide nothing here."), [why_not]))
        rows = []
        for case in found[offset:offset + limit]:
            what = services.todo(case)
            rows.append(Row(case.public_id, title_of(case), [about(case), *map(Label, (what.operator if state == "operator" else what.applicant).values()), case.since], [state_of(case)]))
        return Listing(rows, found.count(), blocks)

    def find(self, pk):
        return Case.objects.select_related("organisation").filter(public_id=pk).first() if len(pk) <= 16 else None

    # -- what is known of it ------------------------------------------------

    @staticmethod
    def identity(case: Case) -> Proof | None:
        """The last one, past its day or not: who was met before is what a new call is held against."""
        return Proof.objects.filter(kind=Proof.IDENTITY, account=case.account).order_by("-id").first() if case.account else None

    @staticmethod
    def acting(case: Case) -> Representative | None:
        return case.organisation.representatives.filter(account=case.account, ended_at__isnull=True).first() if case.organisation and case.account else None

    def asked_for(self, case: Case) -> list[dict]:
        organisation, applicant, rows = case.organisation, _account(case.account), []
        if organisation is not None and not case.about_a_person:
            answer, vat = organisation.vat_answer, organisation.proof(Proof.VAT)
            rows += [(Label("Kind"), Label(organisation.kind_of.name)), (Label("Country"), organisation.country_name),
                     (Label("Where it is found"), f"{case.said.get('register', '')} {case.said.get('number', '')}".strip()), (Label("They say they are"), case.said.get("position", "")),
                     (Label("They may act"), Label(how) if (how := dict(Representative.BASES).get(case.said.get("how", ""), "")) else ""), (Label("VAT id"), organisation.vat_id)]
            if organisation.vat_id:
                rows += [(Label("What VIES says"), Label(vies.TEXTS.get(answer.get("state", ""), "Not looked up yet."))), (Label("Whose it is, to VIES"), answer.get("name", "")), (Label("VIES's reference"), answer.get("reference", "")),
                         (Label("It counts as theirs until"), vat.valid_until if vat else None), (Label("How an operator knows"), SEALED if vat and vat.sealed else "")]
            rows += [(Label("Website"), domains.shown(organisation.domain) if organisation.domain else ""),
                     (Label("The website is theirs"), organisation.proof(Proof.DOMAIN) is not None if organisation.domain else "")]
        elif organisation is not None:
            rows.append((Label("Invited by"), opens("organisation", organisation.public_id, organisation.name)))
        rows += [(Label("Account"), f"{applicant.display_name} <{applicant.email}>" if applicant else ""), (Label("Asked on"), case.created)]
        return [facts(Label("What was asked for"), *rows)]

    def entry(self, case: Case) -> list[dict]:
        kind_of, record = case.organisation.kind_of, case.organisation.record
        out = [notes(Label("Where it is looked up"), [Label(kind_of.exists), *({"label": name, "link": url} for name, url in constants.SOURCES.get(kind_of.key, []))])]
        if record is not None:
            out.append(facts(Label("The register entry"), (Label("Entry in the register"), f"{record.facts['register']} {record.facts['number']}".strip()), (Label("Name"), record.facts["name"]), (Label("Address"), record.facts["address"]),
                             (Label("Link"), link(record.facts["link"]) if record.facts.get("link") else ""), (Label("What it says"), SEALED if record.sealed else ""), (Label("Read on"), record.at)))
        letters = list(case.letters.all())
        if letters:
            out.append(table(Label("Letters"), [Label("Made on"), Label("Sent to"), Label("State"), Label("Good until"), Label("Wrong codes")],
                             [(row.created, row.address, Label("The code was entered") if row.used_at else Label("On its way") if row.live else Label("No longer valid"), row.expires, row.tries or "") for row in letters]))
        return out

    def person(self, case: Case) -> list[dict]:
        identity, call, out = self.identity(case), services.current_call(case), []
        if identity is not None:
            others = services.same_person(identity)
            out.append(facts(Label("The person"), (Label("Checked on"), identity.at), (Label("How"), Label(services.HOW_CHECKED.get(identity.method, ""))), (Label("Document"), Label(dict(constants.DOCUMENTS).get(identity.facts.get("document"), ""))),
                             (Label("Issuing country"), identity.facts.get("country", "")), (Label("Good until"), identity.facts.get("expires", "")), (Label("No longer valid"), "" if identity.holds else Label("A new check is needed.")),
                             (Label("Name and birthday"), SEALED), (Label("Other accounts with this name and birthday"), ", ".join(map(str, others)))))
            if others:
                out.append(notes("", [Label("Twins and namesakes exist: ask before you decide.")]))
        elif case.way != Case.PICTURE and call is None:
            out.append(notes(Label("The person"), [Label("Not met yet, and no call is asked for.")]))
        if case.way != Case.PICTURE and call is not None:
            out.append(facts(Label("The video call"), (Label("Times that suit them"), call.wish), *(((Label("Appointment"), call.at), (Label("Address of the call"), link(call.link))) if call.state == Call.SET else ())))
        if not case.about_a_person:
            acting = self.acting(case)
            out.append(facts(Label("May this person act for it?"), (Label(acting.get_basis_display()), SEALED if acting.sealed else Label("Yes"))) if acting else
                       notes(Label("May this person act for it?"), [Label(case.organisation.kind_of.acts)]))
        return out

    def sheet(self, user, case):
        organisation, what, why_not, first = case.organisation, services.todo(case), services.why_not(user), _account(case.first_by)
        blocks = [notes("", [case.note]) if case.note else None,
                  notes(Label("You read this and decide nothing here."), [why_not]) if why_not and case.is_open else None,
                  notes(Label("To do"), [*map(Label, what.operator.values())], "wait") if what.operator else None,
                  notes(Label("They have to"), [*map(Label, what.applicant.values())], "info") if what.applicant else None,
                  table(Label("The question") if case.about_a_person else Label("The three questions"), [Label("Question"), Label("Answered"), Label("How, or what is missing")],
                        [(Label(q.text), Label("Yes") if q.answered else Label("No"), q.how if q.answered else several(*map(Label, q.lacks or (q.missing,)))) for q in services.questions(case)])]
        if first is not None:
            blocks.append(facts("", (Label("The first operator"), first.display_name), (Label("Decided on"), case.first_at)))
        elif organisation is not None and not case.about_a_person and organisation.kind_of.two_operators and case.is_open:
            blocks.append(notes("", [Label("This kind needs two operators.")]))
        if organisation is not None and case.is_open and not case.about_a_person:
            twin, similar = services.twin(organisation), services.similar(organisation)
            if twin is not None:
                blocks.append(table(Label("The same entry is confirmed already, so this one cannot be confirmed as well"), [Label("Organisation")], [[opens("organisation", twin.public_id, twin.name)]]))
            if similar:
                blocks.append(table(Label("Look twice: confirmed already, and easily taken for it"), [Label("Organisation"), Label("Kind"), Label("Country"), Label("Why")],
                                    [(opens("organisation", o.public_id, o.name), Label(o.kind_of.name), o.country_name, Label(why)) for o, why in similar]))
        blocks += self.asked_for(case)
        if organisation is not None and not case.about_a_person:
            blocks += self.entry(case)
        if case.purpose != Case.RENEWAL:
            blocks += self.person(case)
        papers = list(case.evidence.all())
        if papers:
            blocks.append(files(Label("The picture of the document") if case.way == Case.PICTURE else Label("Papers"), [
                {"name": self.paper_name(p), "title": p.kind_name, "size": f"{p.size / 1000:.0f} kB", "path": f"verify/{case.public_id}/files/{p.pk}", "logged": True} for p in papers]
                if case.is_open and not why_not else [{"name": "", "title": p.kind_name, "size": f"{p.size / 1000:.0f} kB", "path": "", "logged": True} for p in papers]))
        talk = list(case.messages.all())
        if talk:
            blocks.append(table(Label("What was said"), [Label("When"), Label("What"), Label("Text")], [(m.created, Label(m.get_kind_display()), m.text) for m in talk]))
        blocks.append(past("verify_case", case.public_id))
        return Sheet(title_of(case), case.public_id, [state_of(case)], blocks)

    @staticmethod
    def paper_name(row: Evidence) -> str:
        return f"paper-{row.pk}." + {"application/pdf": "pdf", "image/png": "png", "image/jpeg": "jpg"}.get(row.media_type, "bin")

    def file(self, user, case, name, logged):
        """A paper that somebody sent. Opening it is written down, so a call
        that only reads does not get it."""
        if not logged:
            raise Refused("Opening this is written to the audit log: ask for it with POST", "logged", 405)
        if not name.isdecimal() or len(name) > 18:
            return None
        row, data = services.open_paper(case, user, int(name))
        if data is None:
            raise Refused("It does not open: it was sealed with another key, or its file is gone", "sealed", 409)
        answer = HttpResponse(data, content_type=row.media_type)
        answer["Content-Disposition"] = f'attachment; filename="{self.paper_name(row)}"'
        answer["X-Accel-Buffering"] = "no"   # nginx passes it on, and writes no large answer to its disk
        return answer

    # -- what is decided ----------------------------------------------------

    def acts(self, user, case):
        if case is None or not case.is_open or services.why_not(user):
            return []
        organisation, what, replied = case.organisation, services.todo(case), case.replied
        of_it, acts = organisation is not None and not case.about_a_person, []
        if "confirm" in what.operator:
            acts.append(Act("confirm", Label("Confirm") if case.first_by is None else Label("Confirm, as the second operator"), lambda asked: self.confirm(case, asked), DECIDE, (), Label("The applicant is told, and the public page says it."), "main"))
        if of_it and not replied:
            acts += self.entry_acts(case, organisation)
        if case.purpose != Case.RENEWAL and not replied:
            acts += self.person_acts(case)
        acts += self.opening_acts(case)
        if of_it and organisation.vat_id:
            acts.append(Act("vat_again", Label("Ask VIES again"), lambda asked: self.vat_again(case), DECIDE))
            if organisation.vat_answer.get("state") in (vies.UNTOLD, vies.OTHER) and organisation.proof(Proof.VAT) is None:
                acts.append(Act("vat", Label("The VAT id is theirs all the same"), lambda asked: self.say(services.accept_vat, case, asked, Label("The VAT id counts as theirs.")), DECIDE,
                                (Field("text", Label("How you know"), LINES, required=True),),
                                Label("It stands in the imprint of the proven website, on the entry, or on a paper of the tax office.")))
        if replied:
            acts.append(Act("resume", Label("The reply is right: go on"), lambda asked: self.say(services.resume, case, asked, Label("The check goes on.")), DECIDE, (TEXT,), Label("Whoever refused does not decide on the reply."), "main"))
        else:
            acts.append(Act("ask", Label("Ask the applicant"), lambda asked: self.say(services.ask, case, asked, Label("The question is on its way. The case waits for the answer.")), DECIDE,
                            (Field("text", Label("Your question"), LINES, required=True),)))
        acts.append(Act("refuse", Label("Refuse"), lambda asked: self.say(services.refuse, case, asked, Label("Refused, with your reason.")), DECIDE, (Field("text", Label("Reason"), LINES, required=True),),
                        Label("The applicant reads your reason. Refused again, it is refused for good.") if replied else Label("The applicant reads your reason, and may reply once. Another operator decides then."), "danger"))
        return acts

    def entry_acts(self, case: Case, organisation: Organisation) -> list[Act]:
        record = organisation.record
        # What was written down before, to be read against the entry again; from the application only what says where the entry is.
        known = record.facts if record is not None else {"register": case.said.get("register", ""), "number": case.said.get("number", "")}
        acts = [Act("record", Label("Write the entry down again") if record else Label("Write the entry down"), lambda asked: self.record(case, asked), DECIDE, (
            Field("register", Label("Register"), LINE, required=True, value=known.get("register", ""), most=200), Field("number", Label("Number"), LINE, value=known.get("number", ""), most=80),
            Field("name", Label("Name, exactly as the entry has it"), LINE, required=True, value=known.get("name", ""), most=200),
            Field("address", Label("Address, as the entry has it, with the country"), LINES, required=True, value=known.get("address", ""), most=500), Field("link", Label("Link"), LINE, value=known.get("link", ""), most=500),
            Field("said", Label("What the entry says: who may act for it, since when"), LINES)),
            Label("The letter goes to this address and nowhere else: never take it from the applicant. With another address the code of the last letter is worth nothing."), "" if record else "main")]
        if record is not None:
            acts.append(Act("letter", Label("Print the letter"), lambda asked: self.letter(case, asked), DECIDE, (),
                            Label("It goes to the address in the entry. The code is on the paper and nowhere else. Printing again makes another code, and the one before is worth nothing."), "main" if "letter" in services.todo(case).operator else ""))
        return acts

    def person_acts(self, case: Case) -> list[Act]:
        call, acts = services.current_call(case), []
        again = case.account is not None and Proof.objects.filter(kind=Proof.IDENTITY, account=case.account).exists()
        if case.way == Case.PICTURE:
            if case.evidence.exists():
                acts.append(Act("looked", Label("Write down what the document says"), lambda asked: self.met(case, asked, picture=True), DECIDE, self.person_fields(again, picture=True),
                                Label("The picture is deleted then. If you can read the document's number, do not write it down. Somebody under 16 is refused, kindly: we check no child."), "main"))
        elif call is not None:
            acts.append(Act("set_call", Label("Set another time") if call.state == Call.SET else Label("Set the time of the call"), lambda asked: self.set_call(case, asked), DECIDE,
                            (Field("at", Label("When"), TIME, required=True), Field("link", Label("Address of the call"), LINE, required=True, most=500, hint=Label("https://, a room for this call alone"))),
                            Label("It is mailed to the person. Do not record the call."), "" if call.state == Call.SET else "main"))
            if call.state == Call.SET:
                acts += [Act("held", Label("The call was held"), lambda asked: self.met(case, asked, picture=False), DECIDE, self.person_fields(again, picture=False),
                             Label("Do not write the document's number down anywhere, and keep no picture of it."), "main"),
                         Act("call_off", Label("It did not take place"), lambda asked: self.call_off(case, asked), DECIDE, (), Label("The person is told, and may name another time."))]
        if not case.about_a_person and self.acting(case) is None:
            bases = tuple((key, Label(name)) for key, name in Representative.BASES if key in Representative.CHECKED and (key == Representative.SELF) == case.organisation.kind_of.is_person)
            acts.append(Act("acts", Label("They may act for it"), lambda asked: self.may_act(case, asked), DECIDE, (
                Field("basis", Label("What shows it?"), CHOICE, required=True, value=case.said.get("how", "") if case.said.get("how", "") in dict(bases) else bases[0][0], options=bases),
                Field("note", Label("What you saw"), LINES, required=True, most=1000, hint=Label("The line of the entry, or the authority's date and who signed it"))), Label("What you write is sealed. The papers of this case are deleted."),
                "main" if "acts" in services.todo(case).operator else ""))
        return acts

    @staticmethod
    def person_fields(again: bool, picture: bool) -> tuple[Field, ...]:
        compared = (Field("before", Label("Compared with the check before"), CHOICE, options=(("", Label("The same name, birthday and country")), (services.SAME, Label("The same person, with another name or document")),
                                                                                             (services.OTHER, Label("Another person: this account acts for nobody any more")))),) if again else ()
        return (Field("first", Label("First names, all of them"), LINE, most=120), Field("surname", Label("Surname, or a single name"), LINE, required=True, most=120), Field("birthday", Label("Date of birth"), DAY, required=True),
                Field("document", Label("Document"), CHOICE, required=True, value="passport", options=tuple((key, Label(name)) for key, name in constants.DOCUMENTS)),
                Field("country", Label("Issuing country, two letters"), LINE, required=True, most=2), Field("expires", Label("Valid until"), DAY, required=True), *compared,
                Field("seen", Label("I can read all of this on the picture, and nothing on it looks altered.") if picture else Label("I saw the person and the document together, and they match."), TICK, required=True))

    def opening_acts(self, case: Case) -> list[Act]:
        """What is sealed, opened for this one time."""
        acts, identity, organisation = [], self.identity(case), case.organisation
        logged = Label("It is shown this one time. Opening it is written to the audit log.")
        if identity is not None and case.purpose != Case.RENEWAL:
            acts.append(Act("open_person", Label("Open the name and the birthday"), lambda asked: self.open_person(case, asked, identity), DECIDE, (), logged))
        if organisation is not None and not case.about_a_person:
            record, vat, acting = organisation.record, organisation.proof(Proof.VAT), self.acting(case)
            if record is not None and record.sealed or vat is not None and vat.sealed or acting is not None and acting.sealed:
                acts.append(Act("open_notes", Label("Open what was noted"), lambda asked: self.open_notes(case, asked), DECIDE, (), logged))
        return acts

    # -- how it is done -----------------------------------------------------

    @staticmethod
    def say(call, case, asked: Asked, said: Label) -> Label:
        call(case, asked.user, asked["text"])
        return said

    @staticmethod
    def confirm(case, asked: Asked):
        done = services.confirm(case, asked.user)
        return Label("Confirmed.") if done.state == Case.CONFIRMED else Label("You are the first of two operators. Another one confirms it.")

    @staticmethod
    def record(case, asked: Asked):
        services.record_entry(case, asked.user, **checked(forms.RecordForm(asked.values)))
        return Label("The entry is written down.")

    @staticmethod
    def letter(case, asked: Asked):
        row, code = services.make_letter(case, asked.user)
        text = letter_text.compose(case, row, code)
        return Done(Label("Print the letter now: the code is not shown again."), letter={
            "language": text.language, "sender": text.sender, "sender_address": text.sender_address, "address": text.address, "date": text.date, "title": text.title, "before": list(text.before), "code": text.code,
            "after": [{"lead": lead, "text": said} for lead, said in text.after], "small": {"lead": text.small[0], "text": text.small[1]}, "url": text.url,
            "modules": ["".join("1" if dark else "0" for dark in row_) for row_ in text.modules], "signed": text.signed})

    @staticmethod
    def set_call(case, asked: Asked):
        given = checked(forms.SetCallForm({"at": asked["at"].isoformat(), "link": asked["link"]}))
        services.set_call(case, asked.user, given["at"], given["link"])
        return Label("The time and the address of the call are on their way.")

    @staticmethod
    def call_off(case, asked: Asked):
        services.call_off(case, asked.user)
        return Label("The person is told, and may name another time.")

    @staticmethod
    def met(case, asked: Asked, picture: bool):
        given = checked(forms.PersonForm(asked.values, picture=picture, again="before" in asked.values))
        given.pop("seen")
        (services.record_picture if picture else services.record_call)(case, asked.user, **given)
        return Label("The identity is checked. The name and the birthday are sealed.")

    @staticmethod
    def may_act(case, asked: Asked):
        given = checked(forms.ActingForm(asked.values, organisation=case.organisation))
        services.decide_acting(case, asked.user, given["basis"], given["note"])
        return Label("Written down. The papers of this case are deleted.")

    @staticmethod
    def vat_again(case):
        answer = services.look_up_vat(case.organisation)
        return Label(answer.text) if answer is not None else Label("There is no VAT id.")

    @staticmethod
    def open_person(case, asked: Asked, identity: Proof):
        opened = services.open_person(case, asked.user, identity)
        if opened is None:
            return Done(CLOSED)   # no refusal: that somebody tried stays in the audit log
        return Done(Label("Opened, and written to the audit log."), (facts(Label("Opened this one time"), (Label("Name"), opened["name"]), (Label("Date of birth"), opened["birthday"])),))

    @staticmethod
    def open_notes(case, asked: Asked):
        opened = services.open_notes(case, asked.user)
        there = (("record", Label("What the entry says"), case.organisation.record), ("vat", Label("How an operator knows that the VAT id is theirs"), case.organisation.proof(Proof.VAT)),
                 ("acts", Label("What shows that they may act"), CaseKind.acting(case)))
        return Done(Label("Opened, and written to the audit log."), (facts(Label("Opened this one time"), *((label, opened[what] or CLOSED) for what, label, row in there if row is not None and row.sealed)),))


@kind
class OrganisationKind(Kind):
    kind, area, name = "organisation", "verify", Label("Confirmed organisations")
    searches = True

    def on(self):
        return settings.VERIFY

    def listing(self, user, state, words_, offset, limit):
        found = Organisation.objects.filter(proofs__kind=Proof.CONFIRMED).distinct().order_by("name", "id")
        if words_:
            found = found.filter(name__icontains=words_)
        return Listing([Row(o.public_id, o.name, [Label(o.kind_of.name), o.country_name], [self.state(o)]) for o in found[offset:offset + limit]], found.count())

    @staticmethod
    def state(o: Organisation) -> dict:
        return badge(Label("Confirmed"), "good") if o.confirmed else badge(Label("Not confirmed"), "bad")

    def find(self, pk):
        return Organisation.objects.filter(public_id=pk).first() if len(pk) <= 16 else None

    def sheet(self, user, o):
        confirmed = o.confirmed
        proofs = [(Label(p.get_kind_display()), " ".join(filter(None, (str(p.facts.get(name, "")) for name in ("register", "number", "domain", "vat_id")))), p.at, p.valid_until or "", p.withdrawn_at or "", p.withdrawn_why) for p in o.proofs.all()]
        return Sheet(o.name, o.public_id, [self.state(o)], [
            facts("", (Label("Kind"), Label(o.kind_of.name)), (Label("Country"), o.country_name), (Label("Confirmed until"), confirmed.valid_until if confirmed else None)),
            table(Label("What was established"), [Label("What"), Label("Where it is found"), Label("When"), Label("Good until"), Label("Ended"), Label("Why")], proofs),
            table(Label("Who acts for it"), [Label("Account"), Label("How"), Label("Since"), Label("Ended")], [(r.account, Label(r.get_basis_display()), r.created, r.ended_at or "") for r in o.representatives.all()], Label("Nobody.")),
            table(Label("Checks"), [Label("Check"), Label("State"), Label("Asked on")], [(opens("verify", c.public_id, c.public_id), Label(c.get_state_display()), c.created) for c in o.cases.order_by("-id")]),
            past("organisation", o.public_id)])

    def acts(self, user, o):
        if o is None or not o.confirmed or services.why_not(user):
            return []

        def withdraw(asked: Asked) -> Label:
            services.withdraw(o, asked.user, asked["text"])
            return Label("The confirmation is taken back.")
        return [Act("withdraw", Label("Take the confirmation back"), withdraw, DECIDE, (Field("text", Label("Reason"), LINES, required=True),),
                    Label("The organisation reads your reason. The mark and the public page say at once that it is over."), "danger")]


