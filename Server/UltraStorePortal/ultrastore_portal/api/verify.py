"""UltraVerify as a JSON service, for the application (Apps/UltraVerify/core/
VerifyClient.cpp) and for whoever checks a code or a mark.

Anyone, without an account:

    GET    /v1/verify/organisations/<id>     the public page's facts; 404 when it is not confirmed today
    GET    /v1/verify/keys                   {keys: [{kid, alg, key}], seconds}: the Ed25519 keys (base64url) the codes
                                             are signed with that people show, and how long one is good (verify/show.py)

A signed-in person - `Authorization: Bearer <access token>` of a sign-in at
the account that was granted the scope `verify`. Whatever changes something
answers with what it changed, as the GET of it would, and with `said`, the
sentence the page would show:

    GET    /v1/verify/me                     what is proven, the checks, the organisations, what can be shown, who was told
    DELETE /v1/verify/proofs/<kind>          identity, age or phone
    PUT, DELETE /v1/verify/mark              the mark beside an adult's name
    DELETE /v1/verify/told/<id>              the service is told this no more
    POST   /v1/verify/phone                  {number}: a code by text
    POST   /v1/verify/phone/code             {code}
    POST   /v1/verify/show                   {what, organisation?} -> {code, url, name, text, until}

    POST   /v1/verify/cases                  {kind: "identity", way: "call" | "picture"}, or an organisation's application
                                             {kind, name, country, register?, number?, vat_id?, domain?, position?, how?}
    GET    /v1/verify/cases/<id>             the questions, what waits for whom, the letter, the call, what was said
    POST   /v1/verify/cases/<id>/evidence    a picture of the document or a paper: the file itself as the body
    DELETE /v1/verify/cases/<id>/evidence    what was sent is deleted
    POST   /v1/verify/cases/<id>/<action>    code {code}, letter, call {wish}, answer {text}, reply {text}, take_back

    GET    /v1/verify/organisation/<id>      for whoever acts for it: the domain, the people, the invitations
    POST   /v1/verify/organisation/<id>/<action>   domain {domain}, check_domain, invite {email}, uninvite {invitation},
                                             end {account}, leave

Errors are {"error", "error_description"}, the second in words for the
person; a form that is not right (400, `invalid`) names each field as well.
While UltraVerify is off every call is a 404.

The words of the calls are those of the pages: the same forms and the same
functions stand behind both (web/verify.py).

Version: 0.2.0 - the application's calls, the keys
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
from functools import wraps

from django.core.files.uploadedfile import SimpleUploadedFile
from django.http import JsonResponse
from django.utils import timezone
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_safe

from .. import texts
from ..identity import hosts, provider
from ..verify import constants, people, services, show, told
from ..verify.models import Call, Case, Mark, Organisation, PhoneCode, Proof, Representative
from ..web import verify as pages
from ..web import verify_forms as forms
from ..web.utils import too_many
from .affiliates import day, form_errors, not_right
from .feedback import Refused, bearer, body_of, person, refusal, route, text

SCOPE = "verify"


def _open(data: dict | None, problem: str, seconds: int) -> JsonResponse:
    """What is nobody's in particular: any page may read it."""
    if data is None:
        response = JsonResponse({"error": "not_confirmed", "error_description": problem}, status=404)
    else:
        response = JsonResponse(data)
        response["Cache-Control"] = f"public, max-age={seconds}"
    response["Access-Control-Allow-Origin"] = "*"
    return response


@require_safe
def organisation(request, public_id: str):
    return _open(services.mark(public_id), "No organisation with this id is confirmed today.", 300)


@require_safe
def keys(request):
    return _open({"keys": show.keys(), "seconds": constants.SHOW_SECONDS} if services.enabled() else None, "UltraVerify is not switched on.", 3600)


def verify_route(**handlers):
    """An address of the application's: a 404 while UltraVerify is off, 403
    without the scope. What UltraVerify refuses is returned and not raised:
    a try that was counted stays counted."""
    def on(handler):
        @wraps(handler)
        def inner(request, **kwargs):
            if not services.enabled():
                raise Refused(404, "not_found", "UltraVerify is not switched on")
            request.user = person(request)
            if provider.person_with_scope(bearer(request), SCOPE) is None:
                return refusal(request, 403, "insufficient_scope", f"This sign-in was not granted UltraVerify (scope {SCOPE}): sign in again")
            try:
                return handler(request, **kwargs)
            except services.Refused as refused:
                return refusal(request, 409, "refused", str(refused))
        return inner
    return csrf_exempt(route(**{method: on(handler) for method, handler in handlers.items()}))


# ----- as the answers carry it -----

def moment(value) -> str:
    return value.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if value else ""


def proof_out(kind: str, proof: Proof) -> dict:
    out = {"kind": kind, "strength": proof.strength, "method": proof.method, "at": day(proof.at), "until": day(proof.valid_until)}
    if kind == "age":
        out["over"] = proof.facts["over"]
    if kind == "phone":
        out["ends"] = proof.facts["ends"]
    return out


def case_short(case: Case) -> dict:
    todo = services.todo(case)
    return {"id": case.public_id, "purpose": case.purpose, "about_a_person": case.about_a_person, "way": case.way, "state": case.state, "open": case.is_open,
            "organisation": case.organisation.name if case.organisation_id else "", "organisation_id": case.organisation.public_id if case.organisation_id else "",
            "created": day(case.created), "since": day(case.since), "for_you": todo.applicant, "for_us": todo.operator}


def case_out(case: Case) -> dict:
    call, letter = services.current_call(case), case.letters.first() if case.organisation_id else None
    return {
        **case_short(case),
        "questions": [{"key": row.key, "text": row.text, "answered": row.answered, "how": row.how if row.answered else row.missing} for row in services.questions(case)],
        "call": {"state": call.state, "at": moment(call.at), "link": call.link if call.state == Call.SET else "", "wish": call.wish} if call is not None else None,
        "letter": {"sent": day(letter.created), "until": day(letter.expires)} if letter is not None else None,
        "papers": [{"kind": row.media_type, "size": row.size, "sent": day(row.created)} for row in case.evidence.all()],
        "messages": [{"kind": row.kind, "from_us": row.from_operator, "text": row.text, "at": moment(row.created)} for row in case.messages.all()],
        "may_reply": case.may_reply, "takes_paper": case.is_open and case.said.get("how") == Representative.AUTHORITY and not case.about_a_person,
        "page": hosts.verify_url("case", case.public_id)}


def me_out(user) -> dict:
    account = user.pk
    texted = PhoneCode.objects.filter(account=account, used_at__isnull=True, expires__gt=timezone.now()).first()
    identity = services.checked(account)
    mine = Case.objects.filter(account=account).select_related("organisation").order_by("-created")[:50]
    acting = Representative.objects.filter(account=account, ended_at__isnull=True).select_related("organisation")
    again = Case.objects.filter(purpose=Case.RENEWAL, state=Case.APPLICANT, organisation__in=[row.organisation_id for row in acting]).select_related("organisation")
    return {
        "name": user.name, "email": user.email, "proofs": [proof_out(kind, proof) for kind, proof in people.proofs(account).items()], "ends_soon": services.ends_soon(identity),
        "texted": {"ends": texted.ends, "until": moment(texted.expires)} if texted is not None else None, "can_text": texts.can_send(),
        "mark": {"asked": Mark.objects.filter(account=account).exists(), "shown": people.mark_of(account, user.name) is not None,
                 "possible": identity is not None and services.age_over(account) >= constants.ADULT},
        "cases": [case_short(case) for case in [*again, *mine]],
        "organisations": [{"id": row["id"], "name": row["name"], "mark": row["mark"], "until": row["until"], "url": row["url"]} for row in services.acts_for(account)],
        "show": show.choices(user),
        "told": [{"id": row.pk, "service": row.client_name, "scope": row.scope, "strength": row.strength, "first": moment(row.first_at), "last": moment(row.last_at),
                  "ended": moment(row.ended_at), "taken_back": row.ended_by_person} for row in told.told(account)],
        "youngest": constants.YOUNGEST, "adult": constants.ADULT, "copy_for": constants.COPY_FOR, "told_months": constants.TOLD_MONTHS}


def managed_out(request, subject: Organisation) -> dict:
    seen = pages.managed(request, subject)
    confirmed = subject.confirmed
    return {
        "id": subject.public_id, "name": subject.name, "confirmed": confirmed is not None, "until": day(confirmed.valid_until) if confirmed is not None else "",
        "url": hosts.verify_url("organisation", subject.public_id) if confirmed is not None else "", "domain": seen["domain_shown"], "domain_proven": seen["domain"] is not None,
        "domain_path": seen["domain_path"], "domain_line": seen["domain_line"], "may_manage": seen["may_manage"], "acting": seen["mine"] is not None,
        "people": [{"account": row["row"].account, "name": row["name"], "me": row["me"]} for row in seen["people"]],
        "invitations": [{"id": row.pk, "email": row.email, "until": day(row.created + dt.timedelta(days=constants.INVITATION_DAYS))} for row in seen["invited"]]}


# ----- the person -----

def _own_case(request, public_id: str) -> Case:
    case = Case.objects.select_related("organisation").filter(public_id=public_id).first()
    if case is None or not services.is_theirs(case, request.user.pk):
        raise Refused(404, "not_found", "There is no such check")
    return case


def me(request) -> dict:
    return me_out(request.user)


def proof_delete(request, kind: str) -> dict:
    people.delete(request.user, kind)
    return {**me_out(request.user), "said": pages.DELETED[kind]}


def mark_show(request) -> dict:
    people.show_mark(request.user)
    return me_out(request.user)


def mark_hide(request) -> dict:
    people.hide_mark(request.user)
    return me_out(request.user)


def told_end(request, pk: int) -> dict:
    told.take_back(request.user, pk)
    return me_out(request.user)


def phone(request) -> dict:
    number = text(body_of(request), "number", 40, 1)
    if too_many(request, "verify_text", 3, 3600, key=str(request.user.pk)):
        raise Refused(429, "too_many_requests", "Three texts an hour are enough. Try again later.")
    people.send_phone_code(request.user, number)
    return me_out(request.user)


def phone_code(request):
    code = text(body_of(request), "code", 16, 1)
    if too_many(request, "verify_text_code", 10, 900, key=str(request.user.pk)):
        raise Refused(429, "too_many_requests", "Too many tries. Wait fifteen minutes.")
    if people.confirm_phone(request.user, code) is None:
        return refusal(request, 400, "wrong_code", f"That is not the code, or it is older than {constants.PHONE_MINUTES} minutes. Ask for a new one.")
    return me_out(request.user)


def show_code(request) -> dict:
    body = body_of(request)
    if too_many(request, "verify_show", 60, 3600, key=str(request.user.pk)):
        raise Refused(429, "too_many_requests", "That is a lot of codes for one hour. Wait a little.")
    return show.make(request.user, text(body, "what", 16, 1), text(body, "organisation", 32))


# ----- a check -----

def _filled(form_class, body: dict):
    """A page's form, filled from a JSON object; what it has is a text or a number."""
    form = form_class({name: str(body[name]) for name in form_class.base_fields if isinstance(body.get(name), (str, int)) and not isinstance(body[name], bool)})
    return form, not_right(form_errors(form)) if not form.is_valid() else None


def cases(request):
    body = body_of(request)
    if too_many(request, "verify_new", 10, 86400, key=str(request.user.pk)):
        raise Refused(429, "too_many_requests", "That is a lot of applications for one day. Go on tomorrow.")
    if body.get("kind") == Case.IDENTITY:
        return case_out(services.ask_for_identity(request.user, text(body, "way", 8), text(body, "service", 64)))
    form, problem = _filled(forms.OrganisationForm, body)
    return problem if problem is not None else case_out(services.ask_for_organisation(request.user, **form.cleaned_data))


def case(request, public_id: str) -> dict:
    return case_out(_own_case(request, public_id))


def case_act(request, public_id: str, action: str):
    subject = _own_case(request, public_id)
    if action not in pages.ACTIONS or action in ("paper", "picture"):
        raise Refused(404, "not_found", "There is no such call")
    form_class, call = pages.ACTIONS[action]
    given = {}
    if form_class is not None:
        form, problem = _filled(form_class, body_of(request))
        if problem is not None:
            return problem
        given = form.cleaned_data
    said = call(request, subject, given)
    return {**case_out(_own_case(request, public_id)), "said": said}


def evidence(request, public_id: str) -> dict:
    """The file is the body: read into memory, and never written anywhere as it came."""
    subject = _own_case(request, public_id)
    most = constants.EVIDENCE_MB * 1024 * 1024
    data = request.read(most + 1)
    if len(data) > most:
        raise Refused(413, "too_large", f"A picture or a paper is at most {constants.EVIDENCE_MB} MB")
    said = pages.ACTIONS["picture" if subject.about_a_person else "paper"][1](request, subject, {"file": SimpleUploadedFile("sent", data)})
    return {**case_out(_own_case(request, public_id)), "said": said}


def evidence_delete(request, public_id: str) -> dict:
    subject = _own_case(request, public_id)
    for row in subject.evidence.all():
        services.remove_paper(subject, request.user, row.pk)
    return case_out(_own_case(request, public_id))


# ----- an organisation, for whoever acts for it -----

def _managed(request, public_id: str) -> Organisation:
    subject = Organisation.objects.filter(public_id=public_id).first()
    if subject is None or not pages.may_manage(request, subject):
        raise Refused(404, "not_found", "You do not act for an organisation with this id")
    return subject


def managed(request, public_id: str) -> dict:
    return managed_out(request, _managed(request, public_id))


def managed_act(request, public_id: str, action: str):
    subject = _managed(request, public_id)
    if action not in pages.MANAGE:
        raise Refused(404, "not_found", "There is no such call")
    form_class, call = pages.MANAGE[action]
    given = {}
    if form_class is not None:
        form, problem = _filled(form_class, body_of(request))
        if problem is not None:
            return problem
        given = form.cleaned_data
    said = call(request, subject, given)
    subject.refresh_from_db()
    # Whoever steps down, or ends it, has no more to see of it.
    return {**(managed_out(request, subject) if pages.may_manage(request, subject) else {"id": subject.public_id, "name": subject.name, "acting": False}), "said": said}


me_view = verify_route(GET=me)
proof_view = verify_route(DELETE=proof_delete)
mark_view = verify_route(PUT=mark_show, DELETE=mark_hide)
told_view = verify_route(DELETE=told_end)
phone_view = verify_route(POST=phone)
phone_code_view = verify_route(POST=phone_code)
show_view = verify_route(POST=show_code)
cases_view = verify_route(POST=cases)
case_view = verify_route(GET=case)
case_act_view = verify_route(POST=case_act)
evidence_view = verify_route(POST=evidence, DELETE=evidence_delete)
managed_view = verify_route(GET=managed)
managed_act_view = verify_route(POST=managed_act)
