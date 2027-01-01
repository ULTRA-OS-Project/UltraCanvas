"""UltraVerify's part of the operator's pages: the cases that wait, one case
with everything that is decided in it, the letter to print, a sealed name or
a paper opened, and the confirmed organisations.

Every operator reads the queue and a case; only a verifier with the second
factor on changes one or opens what is sealed. That is checked in
verify/services.py, whatever a page shows.

Version: 0.2.0 - the picture of a document
Version: 0.1.0
"""

from __future__ import annotations

from functools import wraps

from django.conf import settings
from django.contrib import messages
from django.contrib.auth import get_user_model
from django.core.paginator import Paginator
from django.http import Http404, HttpResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_POST

from .. import qr
from ..identity import hosts
from ..verify import constants, services
from ..verify.methods import domain as domains
from ..verify.methods import vies
from ..verify.models import Call, Case, Organisation, Proof, Representative
from . import verify_forms as forms
from .utils import operator_required

GERMAN = {"DE", "AT", "CH", "LI", "LU"}


def verify_operator(view):
    """One of these pages: an operator's, and nowhere while UltraVerify is off."""
    @wraps(view)
    @operator_required
    def wrapper(request, *args, **kwargs):
        if not settings.VERIFY:
            raise Http404
        return view(request, *args, **kwargs)
    return wrapper


@verify_operator
def queue(request):
    others = Case.objects.filter(state=Case.APPLICANT).select_related("organisation").order_by("since", "id")
    return render(request, "operator/verify_queue.html", {
        "cases": [{"case": case, "next": ", ".join(services.todo(case).operator.values())} for case in services.waiting()[:200]],
        "others": [{"case": case, "next": ", ".join(services.todo(case).applicant.values())} for case in others[:200]],
        "decided": Case.objects.exclude(state__in=Case.OPEN).select_related("organisation").order_by("-since")[:20],
        "missing": services.missing(), "why_not": services.why_not(request.user), "kinds": constants.KINDS})


def _case(public_id: str) -> Case:
    return get_object_or_404(Case.objects.select_related("organisation"), public_id=public_id)


# What a verifier does in a case: the form it takes, and what it calls.
def _record(request, case, given):
    services.record_entry(case, request.user, **given)
    return "The entry is written down."


def _set_call(request, case, given):
    services.set_call(case, request.user, given["at"], given["link"])
    return "The time and the address of the call are on their way."


def _call_off(request, case, given):
    services.call_off(case, request.user)
    return "The person is told, and may name another time."


def _held(request, case, given):
    given.pop("seen")
    services.record_call(case, request.user, **given)
    return "The identity is checked. The name and the birthday are sealed."


def _looked(request, case, given):
    given.pop("seen")
    services.record_picture(case, request.user, **given)
    return "The identity is checked, and the picture is deleted. The name and the birthday are sealed."


def _acts(request, case, given):
    services.decide_acting(case, request.user, given["basis"], given["note"])
    return "Written down. The papers of this case are deleted."


def _vat(request, case, given):
    services.accept_vat(case, request.user, given["text"])
    return "The VAT id counts as theirs."


def _vat_again(request, case, given):
    answer = services.look_up_vat(case.organisation)
    return answer.text if answer is not None else "There is no VAT id."


def _ask(request, case, given):
    services.ask(case, request.user, given["text"])
    return "The question is on its way. The case waits for the answer."


def _confirm(request, case, given):
    done = services.confirm(case, request.user)
    return "Confirmed." if done.state == Case.CONFIRMED else "You are the first of two operators. Another one confirms it."


def _refuse(request, case, given):
    services.refuse(case, request.user, given["text"])
    return "Refused, with your reason."


def _resume(request, case, given):
    services.resume(case, request.user, given["text"])
    return "The check goes on."


ACTIONS = {"record": (forms.RecordForm, _record), "set_call": (forms.SetCallForm, _set_call), "call_off": (None, _call_off), "held": (forms.PersonForm, _held), "looked": (forms.PersonForm, _looked),
           "acts": (forms.ActingForm, _acts), "vat": (forms.NoteForm, _vat), "vat_again": (None, _vat_again), "ask": (forms.NoteForm, _ask),
           "confirm": (None, _confirm), "refuse": (forms.NoteForm, _refuse), "resume": (forms.NoteForm, _resume)}


def _form(name: str, case: Case, data=None):
    kind = ACTIONS[name][0]
    extra = {"organisation": case.organisation, "initial": {"basis": case.said.get("how", "")}} if name == "acts" else {}
    if name in ("held", "looked"):
        extra["picture"] = name == "looked"
        extra["again"] = case.account is not None and Proof.objects.filter(kind=Proof.IDENTITY, account=case.account).exists()
    if name == "record" and case.organisation is not None:
        # What was written down before, to be read against the entry again;
        # from the application only what says where the entry is.
        record = case.organisation.record
        extra["initial"] = record.facts if record is not None else {"register": case.said.get("register", ""), "number": case.said.get("number", "")}
    return kind(data, prefix=name, **extra)


@verify_operator
@never_cache
def case(request, public_id: str):
    case = _case(public_id)
    why_not = services.why_not(request.user)
    bound_name, bound = "", None
    if request.method == "POST":
        action = request.POST.get("action", "")
        if action not in ACTIONS or action in ("acts", "record", "vat_again") and case.organisation is None:
            raise Http404
        if why_not:
            messages.error(request, why_not)
            return redirect("operator:verify_case", case.public_id)
        bound = _form(action, case, request.POST) if ACTIONS[action][0] else None
        if bound is None or bound.is_valid():
            try:
                messages.success(request, ACTIONS[action][1](request, case, bound.cleaned_data if bound else {}))
                return redirect("operator:verify_case", case.public_id)
            except services.Refused as refused:
                if bound is None:
                    messages.error(request, str(refused))
                    return redirect("operator:verify_case", case.public_id)
                bound.add_error(None, str(refused))
        bound_name = action
        case = _case(public_id)
    return _show_case(request, case, why_not, bound_name, bound)


def _show_case(request, case: Case, why_not: str, bound_name: str = "", bound=None, person: dict | None = None, notes: dict | None = None):
    organisation = case.organisation
    shown = {name: _form(name, case) for name, (form, _) in ACTIONS.items() if form and (organisation is not None or name not in ("acts", "record"))}
    if bound is not None:
        shown[bound_name] = bound
    # The last one, past its day or not: who was met before is what a new call is held against.
    identity = Proof.objects.filter(kind=Proof.IDENTITY, account=case.account).order_by("-id").first() if case.account else None
    call = services.current_call(case)
    applicant = get_user_model().objects.filter(pk=case.account).first() if case.account else None
    what = services.todo(case)
    return render(request, "operator/verify_case.html", {
        "case": case, "organisation": organisation, "kind": organisation.kind_of if organisation else None, "applicant": applicant,
        "questions": services.questions(case), "todo": what, "may_confirm": "confirm" in what.operator, "forms": shown, "failed": bound_name, "why_not": why_not,
        "record": organisation.record if organisation else None, "vat": organisation.proof(Proof.VAT) if organisation else None,
        "vat_open": organisation is not None and organisation.vat_answer.get("state") in (vies.UNTOLD, vies.OTHER) and organisation.proof(Proof.VAT) is None,
        "vat_text": vies.TEXTS.get(organisation.vat_answer.get("state", ""), "") if organisation else "",
        "domain": organisation.proof(Proof.DOMAIN) if organisation else None, "domain_shown": domains.shown(organisation.domain) if organisation else "",
        "sources": constants.SOURCES.get(organisation.kind, []) if organisation else [],
        "similar": services.similar(organisation) if organisation and case.is_open else [], "twin": services.twin(organisation) if organisation and case.is_open else None,
        "representative": organisation.representatives.filter(account=case.account, ended_at__isnull=True).first() if organisation and case.account else None,
        "how": dict(Representative.BASES).get(case.said.get("how", ""), ""), "identity": identity, "identity_over": identity is not None and not identity.holds, "document": dict(constants.DOCUMENTS).get(identity.facts.get("document")) if identity else "",
        "same_person": services.same_person(identity) if identity else [], "person": person, "notes": notes, "call": call, "call_set": call is not None and call.state == Call.SET,
        "letters": case.letters.all(), "papers": case.evidence.all(), "talk": case.messages.all(), "countries": forms.COUNTRY_LIST,
        "first": get_user_model().objects.filter(pk=case.first_by).first() if case.first_by else None})


@verify_operator
@never_cache
@require_POST
def letter(request, public_id: str):
    """The letter, to be printed from this page: the code is on it and is
    never shown again. Loading the page anew makes another code."""
    case = _case(public_id)
    try:
        row, code = services.make_letter(case, request.user)
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("operator:verify_case", case.public_id)
    url = hosts.verify_url("case", case.public_id)
    return render(request, "operator/verify_letter.html", {
        "case": case, "name": case.organisation.record.facts["name"], "letter": row, "code": code, "url": url, "qr": qr.svg(qr.encode(url), size=120), "german": case.organisation.country in GERMAN,
        "sender": settings.SELLER_NAME, "sender_address": settings.SELLER_ADDRESS, "today": timezone.localdate(), "days": constants.LETTER_DAYS,
        "tries": constants.LETTER_TRIES, "support": settings.SUPPORT_EMAIL})


@verify_operator
@never_cache
@require_POST
def person(request, public_id: str):
    """The sealed name and birthday, shown on this one page."""
    case = _case(public_id)
    proof = get_object_or_404(Proof, pk=request.POST.get("proof") if request.POST.get("proof", "").isdecimal() else 0)
    try:
        opened = services.open_person(case, request.user, proof)
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("operator:verify_case", case.public_id)
    if opened is None:
        messages.error(request, "It does not open: it was sealed with another key.")
        return redirect("operator:verify_case", case.public_id)
    return _show_case(request, _case(public_id), "", person=opened)


@verify_operator
@never_cache
@require_POST
def notes(request, public_id: str):
    """What was noted about people, shown on this one page."""
    case = _case(public_id)
    try:
        opened = services.open_notes(case, request.user)
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("operator:verify_case", case.public_id)
    return _show_case(request, _case(public_id), "", notes=opened)


@verify_operator
@never_cache
@require_POST
def paper(request, public_id: str, pk: int):
    """A paper somebody sent, in a page that can run nothing."""
    case = _case(public_id)
    try:
        row, data = services.open_paper(case, request.user, pk)
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("operator:verify_case", case.public_id)
    if data is None:
        messages.error(request, "It does not open: it was sealed with another key, or its file is gone.")
        return redirect("operator:verify_case", case.public_id)
    response = HttpResponse(data, content_type=row.media_type)
    ending = {"application/pdf": "pdf", "image/png": "png", "image/jpeg": "jpg"}[row.media_type]
    # A PDF is saved and opened by the reader of the machine: a browser shows none in a sandbox.
    response["Content-Disposition"] = f'{"attachment" if ending == "pdf" else "inline"}; filename="paper-{row.pk}.{ending}"'
    response["X-Accel-Buffering"] = "no"   # nginx passes it on, and writes no large answer to its disk
    response["Content-Security-Policy"] = "sandbox; default-src 'none'; img-src 'self' data:; style-src 'unsafe-inline'"
    return response


@verify_operator
def organisations(request):
    query = request.GET.get("q", "").strip()
    rows = Organisation.objects.filter(proofs__kind=Proof.CONFIRMED).distinct()
    if query:
        rows = rows.filter(name__icontains=query)
    page = Paginator(rows.order_by("name", "id"), 50).get_page(request.GET.get("page"))
    return render(request, "operator/verify_organisations.html", {"page": page, "q": query, "rows": [{"organisation": row, "confirmed": row.confirmed} for row in page]})


@verify_operator
def organisation(request, public_id: str):
    row = get_object_or_404(Organisation, public_id=public_id)
    form = forms.NoteForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        try:
            services.withdraw(row, request.user, form.cleaned_data["text"])
            messages.success(request, "The confirmation is taken back.")
            return redirect("operator:verify_organisation", row.public_id)
        except services.Refused as refused:
            form.add_error(None, str(refused))
    return render(request, "operator/verify_organisation.html", {
        "organisation": row, "confirmed": row.confirmed, "proofs": row.proofs.all(), "people": row.representatives.all(), "cases": row.cases.order_by("-id"), "form": form,
        "why_not": services.why_not(request.user)})
