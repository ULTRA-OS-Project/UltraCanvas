"""UltraVerify's pages for the people it is about: asking for a check, what
it waits for, the people who act for an organisation - and the public page
of a confirmed one, which every mark links to (verify/services.py).

They exist while ULTRASTORE_PORTAL_VERIFY is on: at its own host when it has
one, under <root>/verify/ otherwise (identity/hosts.py, verify_page).

Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
from functools import wraps

from django.contrib import messages
from django.contrib.auth import get_user_model
from django.contrib.auth.decorators import login_required
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt, csrf_protect
from django.views.decorators.http import require_POST

from ..identity.hosts import verify_page
from ..verify import constants, services
from ..verify.methods import document as papers
from ..verify.methods import domain as domains
from ..verify.models import Call, Case, Organisation, Proof, Representative
from . import verify_forms as forms
from .utils import too_many


@verify_page
def home(request):
    if not request.user.is_authenticated:
        return render(request, "verify/about.html", {"kinds": constants.KINDS.values()})
    account = request.user.pk
    acting = Representative.objects.filter(account=account, ended_at__isnull=True).select_related("organisation")
    identity = services.identity_of(account)
    return render(request, "verify/home.html", {
        "cases": Case.objects.filter(account=account).select_related("organisation").order_by("-created")[:50],
        "looked_at_again": Case.objects.filter(purpose=Case.RENEWAL, state=Case.APPLICANT, organisation__in=[row.organisation_id for row in acting]).select_related("organisation"),
        "acting": [row for row in acting if row.organisation.confirmed], "identity": identity, "ends_soon": services.ends_soon(identity),
        "identity_open": Case.objects.filter(account=account, purpose=Case.IDENTITY, state__in=Case.OPEN).exists()})


@verify_page
@login_required
def new(request):
    form = forms.OrganisationForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        if too_many(request, "verify_new", 10, 86400, key=str(request.user.pk)):
            messages.error(request, "That is a lot of applications for one day. Go on tomorrow.")
            return redirect("verify:home")
        try:
            case = services.ask_for_organisation(request.user, **form.cleaned_data)
        except services.Refused as refused:
            form.add_error(None, str(refused))
        else:
            return redirect("verify:case", case.public_id)
    return render(request, "verify/new.html", {"form": form, "countries": forms.COUNTRY_LIST, "kinds": constants.KINDS.values()})


@verify_page
@login_required
@require_POST
def identity(request):
    """A person who sells alone asks for their own check."""
    try:
        case = services.ask_for_identity(request.user)
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("verify:home")
    return redirect("verify:case", case.public_id)


@verify_page
@login_required
@require_POST
def identity_withdraw(request):
    services.withdraw_identity(request.user)
    messages.success(request, "Your identity check is deleted, with your name and birthday.")
    return redirect("verify:home")


def _case(request, public_id: str) -> Case:
    case = get_object_or_404(Case.objects.select_related("organisation"), public_id=public_id)
    if not services.is_theirs(case, request.user.pk):
        raise Http404
    return case


# What the person may do in a case: the form it takes, and what it calls.
def _enter_code(request, case, given):
    if too_many(request, "verify_code", 20, 3600, key=str(request.user.pk)):
        raise services.Refused("Too many tries. Wait an hour.")
    services.enter_code(case, request.user, given["code"])
    return "The code is right: the address is proven."


def _ask_for_letter(request, case, given):
    services.ask_for_letter(case, request.user)
    return "We send another letter. The code in the last one is worth nothing now."


def _ask_for_call(request, case, given):
    services.ask_for_call(case, request.user, given["wish"])
    return "We write to you with the time of the call and its address."


def _send_paper(request, case, given):
    services.send_paper(case, request.user, given["file"])
    return "The paper is here, encrypted. It is deleted once it is decided on."


def _answer(request, case, given):
    services.answer_question(case, request.user, given["text"])
    return "Your answer is here."


def _reply(request, case, given):
    services.reply(case, request.user, given["text"])
    return "Your reply is here. Somebody who did not decide before looks at it."


def _take_back(request, case, given):
    services.take_back(case, request.user)
    return "The check is taken back."


ACTIONS = {"code": (forms.CodeForm, _enter_code), "letter": (None, _ask_for_letter), "call": (forms.CallForm, _ask_for_call), "paper": (forms.PaperForm, _send_paper),
           "answer": (forms.TextForm, _answer), "reply": (forms.TextForm, _reply), "take_back": (None, _take_back)}


def in_memory(view):
    """A page that takes papers. The handler has to be in place before
    anything reads the form, and the check of the form's token reads it: so
    that check is done here, right after, and not by the middleware."""
    protected = csrf_protect(view)

    @csrf_exempt
    @wraps(view)
    def wrapper(request, *args, **kwargs):
        request.upload_handlers = [papers.InMemory(request)]
        return protected(request, *args, **kwargs)
    return wrapper


@in_memory
@verify_page
@login_required
@never_cache
def case(request, public_id: str):
    case = _case(request, public_id)
    shown = {name: form(prefix=name) for name, (form, _) in ACTIONS.items() if form}
    if request.method == "POST":
        action = request.POST.get("action", "")
        if action not in ACTIONS:
            raise Http404
        form, call = ACTIONS[action]
        bound = form(request.POST, request.FILES, prefix=action) if form else None
        if bound is None or bound.is_valid():
            try:
                messages.success(request, call(request, case, bound.cleaned_data if bound else {}))
                return redirect("verify:case", case.public_id)
            except services.Refused as refused:
                if bound is None:
                    messages.error(request, str(refused))
                    return redirect("verify:case", case.public_id)
                bound.add_error(None, str(refused))
        shown[action] = bound
        case = _case(request, public_id)
        if action not in services.todo(case).applicant and bound.non_field_errors():   # the last wrong try: its form is gone, and what was wrong is still to be said
            messages.error(request, " ".join(bound.non_field_errors()))
    todo = services.todo(case)
    call = services.current_call(case)
    letter = case.letters.first() if case.organisation_id else None
    return render(request, "verify/case.html", {
        "case": case, "organisation": case.organisation, "questions": services.questions(case), "todo": todo, "forms": shown, "call": call,
        "call_set": call is not None and call.state == Call.SET, "letter": letter, "papers": case.evidence.all(), "talk": case.messages.all(),
        "letter_again_days": constants.LETTER_AGAIN_DAYS, "lapse_days": constants.LAPSE_DAYS, "evidence_days": constants.EVIDENCE_DAYS})


@verify_page
@login_required
@require_POST
def paper_remove(request, public_id: str, pk: int):
    case = _case(request, public_id)
    try:
        services.remove_paper(case, request.user, pk)
        messages.success(request, "The paper is deleted.")
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("verify:case", case.public_id)


# ------------------------------------------------- an organisation's own page

def _may_manage(request, organisation: Organisation) -> bool:
    """Whoever acts for it, and whoever applies for it (the domain can be
    proven meanwhile)."""
    return services.is_representative(request.user.pk, organisation) or organisation.cases.filter(
        account=request.user.pk, purpose=Case.ORGANISATION, state__in=Case.OPEN).exists()


def _manages(request, public_id: str) -> Organisation:
    organisation = get_object_or_404(Organisation, public_id=public_id)
    if not _may_manage(request, organisation):
        raise Http404
    return organisation


def _set_domain(request, organisation, given):
    services.set_domain(organisation, request.user, given["domain"])
    return "The domain is changed. Put the file on it and check it."


def _check_domain(request, organisation, given):
    if too_many(request, "verify_domain", 20, 3600, key=str(request.user.pk)):
        raise services.Refused("Too many tries. Wait an hour.")
    return services.check_domain(organisation, request.user)


def _invite(request, organisation, given):
    if too_many(request, "verify_invite", 20, 86400, key=str(request.user.pk)):
        raise services.Refused("Too many invitations for one day.")
    services.invite(organisation, request.user, given["email"])
    return f"The invitation is on its way to {given['email']}."


def _end(request, organisation, given):
    account = request.POST.get("account", "")
    services.end_representative(organisation, request.user, int(account) if account.isdecimal() else 0)
    return "They do not act for it any more."


def _uninvite(request, organisation, given):
    pk = request.POST.get("invitation", "")
    services.take_back_invitation(organisation, request.user, int(pk) if pk.isdecimal() else 0)
    return "The invitation is taken back: its link does nothing any more."


def _leave(request, organisation, given):
    services.leave(organisation, request.user)
    return "The confirmation is ended."


MANAGE = {"domain": (forms.DomainForm, _set_domain), "check_domain": (None, _check_domain), "invite": (forms.InviteForm, _invite), "uninvite": (None, _uninvite), "end": (None, _end), "leave": (None, _leave)}


@verify_page
@login_required
@never_cache
def manage(request, public_id: str):
    organisation = _manages(request, public_id)
    shown = {"domain": forms.DomainForm(prefix="domain", initial={"domain": domains.shown(organisation.domain)}), "invite": forms.InviteForm(prefix="invite")}
    if request.method == "POST":
        action = request.POST.get("action", "")
        if action not in MANAGE:
            raise Http404
        form, call = MANAGE[action]
        bound = form(request.POST, prefix=action) if form else None
        if bound is None or bound.is_valid():
            try:
                messages.success(request, call(request, organisation, bound.cleaned_data if bound else {}))
                return redirect("verify:manage", organisation.public_id) if _may_manage(request, organisation) else redirect("verify:home")
            except services.Refused as refused:
                if bound is None:
                    messages.error(request, str(refused))
                    return redirect("verify:manage", organisation.public_id)
                bound.add_error(None, str(refused))
        shown[action] = bound
        organisation.refresh_from_db()
    acting = list(organisation.representatives.filter(ended_at__isnull=True))
    names = {user.pk: user.display_name for user in get_user_model().objects.filter(pk__in=[row.account for row in acting])}
    mine = next((row for row in acting if row.account == request.user.pk), None)
    return render(request, "verify/manage.html", {
        "organisation": organisation, "confirmed": organisation.confirmed, "domain": organisation.proof(Proof.DOMAIN), "vat": organisation.proof(Proof.VAT),
        "domain_shown": domains.shown(organisation.domain), "domain_line": domains.line(organisation), "domain_path": domains.PATH, "forms": shown,
        "people": [{"row": row, "name": names.get(row.account, "an account that is closed"), "me": row.account == request.user.pk} for row in acting],
        "may_manage": mine is not None and mine.basis in Representative.CHECKED, "mine": mine, "invited": organisation.invitations.all()})


@verify_page
@login_required
@never_cache
def join(request, token: str):
    """The mailed invitation to act for an organisation."""
    row = services.invitation(token)
    if row is None:
        return render(request, "verify/gone.html", {"title": "This invitation has run out", "text": "Ask whoever sent it for a new one."}, status=404)
    if request.method == "POST":
        try:
            case = services.join(row, request.user)
        except services.Refused as refused:
            messages.error(request, str(refused))
            return redirect("verify:home")
        if case is None:
            messages.success(request, f"You act for {row.organisation.name} now.")
            return redirect("verify:manage", row.organisation.public_id)
        return redirect("verify:case", case.public_id)
    return render(request, "verify/join.html", {"organisation": row.organisation, "identified": services.identified(request.user.pk)})


# ------------------------------------------------------------ the public page

@verify_page
def organisation(request, public_id: str):
    """What everybody may know of a confirmed organisation. One that was
    confirmed and is not any more says just that; of any other there is no
    page, not even that it applied."""
    row = get_object_or_404(Organisation, public_id=public_id)
    shown = services.public(row)
    if shown is None:
        if not row.proofs.filter(kind=Proof.CONFIRMED).exists():
            raise Http404
        return render(request, "verify/gone.html", {"title": "This confirmation is over", "text": "It ended, or it was taken back. A mark that leads here says nothing any more."},
                      status=410)
    return render(request, "verify/organisation.html", {
        "shown": shown, "since": dt.date.fromisoformat(shown["since"]), "until": dt.date.fromisoformat(shown["until"])})
