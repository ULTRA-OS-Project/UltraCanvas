"""UltraVerify's pages for the people it is about: what is proven of them, who
was told what, a code to show, asking for a check and what it waits for, the
people who act for an organisation - and for everybody the page a mark links
to and the one that says what a shown code says (verify/services.py,
people.py, told.py, show.py).

They exist while ULTRASTORE_PORTAL_VERIFY is on: at its own host when it has
one, under <root>/verify/ otherwise (identity/hosts.py, verify_page).

Version: 0.2.0 - a person's proofs, the picture, the phone number, the mark, the code to show, who was told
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
from django.urls import reverse
from django.utils import timezone
from django.views.decorators.cache import never_cache
from django.views.decorators.csrf import csrf_exempt, csrf_protect
from django.views.decorators.http import require_POST, require_safe

from .. import qr, texts
from ..identity.hosts import verify_page
from ..identity.models import Client
from ..verify import constants, people, services, show, told
from ..verify.methods import document as papers
from ..verify.methods import domain as domains
from ..verify.models import Call, Case, Mark, Organisation, PhoneCode, Proof, Representative
from . import verify_forms as forms
from .utils import too_many


def _mine(request, phone=None, code=None):
    """Everything of this account, on one page. `phone` and `code` are their
    forms as they were sent, when something was wrong with them."""
    account = request.user.pk
    acting = Representative.objects.filter(account=account, ended_at__isnull=True).select_related("organisation")
    held = people.proofs(account)
    identity = held.get("identity")
    texted = PhoneCode.objects.filter(account=account, used_at__isnull=True, expires__gt=timezone.now()).first()
    return render(request, "verify/home.html", {
        "held": held, "how": services.HOW_CHECKED.get(identity.method, "") if identity else "", "mark": people.mark_of(account, request.user.name),
        "mark_asked": Mark.objects.filter(account=account).exists(), "may_mark": identity is not None and services.age_over(account) >= constants.ADULT,
        "to_show": show.choices(request.user), "told": told.told(account)[:3], "picture": identity is None or services.ends_soon(identity) and not identity.at_least(Proof.MET),
        "met": identity is not None and identity.at_least(Proof.MET), "phone_form": phone or forms.PhoneForm(prefix="phone"), "code_form": code or forms.PhoneCodeForm(prefix="texted"),
        "texted": texted, "can_text": texts.can_send(), "youngest": constants.YOUNGEST, "adult": constants.ADULT,
        "cases": Case.objects.filter(account=account).select_related("organisation").order_by("-created")[:50],
        "looked_at_again": Case.objects.filter(purpose=Case.RENEWAL, state=Case.APPLICANT, organisation__in=[row.organisation_id for row in acting]).select_related("organisation"),
        "acting": [row for row in acting if row.organisation.confirmed], "identity": identity, "ends_soon": services.ends_soon(identity),
        "open_check": people.open_check(account)})


@verify_page
def home(request):
    return _mine(request) if request.user.is_authenticated else render(request, "verify/about.html", {"kinds": constants.KINDS.values()})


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
    """Somebody asks for their own check, by a call or by a picture."""
    if too_many(request, "verify_identity", 10, 86400, key=str(request.user.pk)):
        messages.error(request, "That is a lot of checks for one day. Go on tomorrow.")
        return redirect("verify:home")
    try:
        case = services.ask_for_identity(request.user, request.POST.get("way", Case.CALL), request.POST.get("service", ""))
    except services.Refused as refused:
        messages.error(request, str(refused))
        return redirect("verify:home")
    return redirect("verify:case", case.public_id)


DELETED = {"identity": "Your identity check is deleted, with your name and birthday.", "age": "The proof of your age is deleted, and your identity check with it.",
           "phone": "The proof of your phone number is deleted."}


@verify_page
@login_required
@require_POST
def proof_delete(request, kind: str):
    if kind not in DELETED:
        raise Http404
    try:
        people.delete(request.user, kind)
        messages.success(request, DELETED[kind])
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("verify:home")


@verify_page
@login_required
@never_cache
def get(request):
    """Where a service's question leads that cannot be answered yet: the check
    it takes, and the way back to the service."""
    came = told.came_for(request.GET.get("for", ""))
    client = Client.objects.filter(client_id=came["client"], active=True).first() if came else None
    if client is None:
        messages.info(request, "That link has run out. Here is everything you can have checked.")
        return redirect("verify:home")
    account = request.user.pk
    said = told.sayable(request.user, client, came["what"])
    missing = [what for what in told.asked(came["what"]) if what not in said]
    wanted = max((told.AGE_SCOPES.get(what, 0) for what in missing), default=0)
    checked = services.checked(account, client.verify_least)
    return render(request, "verify/get.html", {
        "client": client, "back": came["back"], "said": list(said.values()), "missing": [told.SCOPES[what] for what in missing],
        "too_young": bool(wanted) and checked is not None and services.age_over(account) < wanted, "organisations": "organisations" in missing,
        "needs_check": checked is None and bool(missing), "picture": client.verify_least == Proof.SEEN and services.checked(account) is None, "open_check": people.open_check(account),
        "youngest": constants.YOUNGEST})


# ----------------------------------------- the phone number, the mark, the code

@verify_page
@login_required
@never_cache
@require_POST
def phone(request):
    user, action = request.user, request.POST.get("action", "")
    if action == "send":
        form = forms.PhoneForm(request.POST, prefix="phone")
        if form.is_valid():
            if too_many(request, "verify_text", 3, 3600, key=str(user.pk)):
                form.add_error(None, "Three texts an hour are enough. Try again later.")
            else:
                try:
                    number = people.send_phone_code(user, form.cleaned_data["number"])
                    messages.success(request, f"A code is on its way to {number}. It is good for {constants.PHONE_MINUTES} minutes.")
                    return redirect(f"{reverse('verify:home')}#phone")
                except services.Refused as refused:
                    form.add_error(None, str(refused))
        return _mine(request, phone=form)
    form = forms.PhoneCodeForm(request.POST, prefix="texted")
    if form.is_valid():
        if too_many(request, "verify_text_code", 10, 900, key=str(user.pk)):
            form.add_error(None, "Too many tries. Wait fifteen minutes.")
        elif people.confirm_phone(user, form.cleaned_data["code"]) is not None:
            messages.success(request, "Your phone number is proven.")
            return redirect("verify:home")
        else:
            form.add_error("code", f"That is not the code, or it is older than {constants.PHONE_MINUTES} minutes. Ask for a new one.")
    return _mine(request, code=form)


@verify_page
@login_required
@require_POST
def mark(request):
    try:
        if request.POST.get("action") == "hide":
            people.hide_mark(request.user)
            messages.success(request, "Your name has no mark any more.")
        else:
            people.show_mark(request.user)
            messages.success(request, "Your name has the mark now: a review you sign with it shows it.")
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("verify:home")


@verify_page
@login_required
@never_cache
def told_page(request):
    if request.method == "POST":
        pk = request.POST.get("row", "")
        try:
            row = told.take_back(request.user, int(pk) if pk.isdecimal() else 0)
            messages.success(request, f"{row.client_name} is told this no more. What it knows already, it has to forget when you ask it to.")
        except services.Refused as refused:
            messages.error(request, str(refused))
        return redirect("verify:told")
    return render(request, "verify/told.html", {"rows": [{"row": row, "what": told.SCOPES.get(row.scope, row.scope)} for row in told.told(request.user.pk)], "months": constants.TOLD_MONTHS})


@verify_page
@login_required
@never_cache
def show_page(request):
    """A code to show. It is made by a press of a button, and the page it is
    on is kept nowhere."""
    made = None
    if request.method == "POST":
        if too_many(request, "verify_show", 60, 3600, key=str(request.user.pk)):
            messages.error(request, "That is a lot of codes for one hour. Wait a little.")
            return redirect("verify:show")
        try:
            what, _, organisation = request.POST.get("what", "").partition(":")
            made = show.make(request.user, what, organisation)
        except services.Refused as refused:
            messages.error(request, str(refused))
            return redirect("verify:show")
    return render(request, "verify/show.html", {
        "choices": show.choices(request.user), "made": made, "qr": qr.svg(qr.encode(made["url"]), size=320, title="The code to scan") if made else "", "seconds": constants.SHOW_SECONDS})


@verify_page
@never_cache
@require_safe
def check(request, code: str = ""):
    """What a code says that somebody shows: for everybody, without an
    account. The address in a QR code leads here; the application reads the
    same code without a network."""
    code = code or request.GET.get("code", "").strip().rstrip("/").rpartition("/")[2]
    shown, problem = None, ""
    if code:
        try:
            shown = show.check(code)
        except services.Refused as refused:
            problem = str(refused)
    return render(request, "verify/check.html", {"shown": shown, "problem": problem, "at": dt.datetime.fromtimestamp(shown.at, dt.timezone.utc) if shown else None,
                                                 "strength": dict(Proof.STRENGTHS).get(shown.strength, "") if shown else ""})


@verify_page
@require_safe
def person(request, public_id: str):
    """What everybody may know of an adult who has the mark. One who has none
    today has no page, and nothing says whether they ever had one."""
    shown = people.public_person(public_id)
    if shown is None:
        raise Http404
    return render(request, "verify/person.html", {"shown": shown, "strength": dict(Proof.STRENGTHS)[shown["strength"]], "url": request.build_absolute_uri()})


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


def _send_picture(request, case, given):
    services.send_picture(case, request.user, given["file"])
    return "The picture is here, encrypted. It is deleted once it is decided on."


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
           "picture": (forms.PictureForm, _send_picture),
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
        "service": Client.objects.filter(client_id=case.said.get("service", ""), active=True).first() if case.said.get("service") else None,
        "copy_for": constants.COPY_FOR, "today": timezone.localdate(), "letter_again_days": constants.LETTER_AGAIN_DAYS, "lapse_days": constants.LAPSE_DAYS, "evidence_days": constants.EVIDENCE_DAYS})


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

def may_manage(request, organisation: Organisation) -> bool:
    """Whoever acts for it, and whoever applies for it (the domain can be
    proven meanwhile)."""
    return services.is_representative(request.user.pk, organisation) or organisation.cases.filter(
        account=request.user.pk, purpose=Case.ORGANISATION, state__in=Case.OPEN).exists()


def _manages(request, public_id: str) -> Organisation:
    organisation = get_object_or_404(Organisation, public_id=public_id)
    if not may_manage(request, organisation):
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
    services.end_representative(organisation, request.user, given["account"])
    return "They do not act for it any more."


def _uninvite(request, organisation, given):
    services.take_back_invitation(organisation, request.user, given["invitation"])
    return "The invitation is taken back: its link does nothing any more."


def _leave(request, organisation, given):
    services.leave(organisation, request.user)
    return "The confirmation is ended."


MANAGE = {"domain": (forms.DomainForm, _set_domain), "check_domain": (None, _check_domain), "invite": (forms.InviteForm, _invite), "uninvite": (forms.UninviteForm, _uninvite),
          "end": (forms.EndForm, _end), "leave": (None, _leave)}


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
                return redirect("verify:manage", organisation.public_id) if may_manage(request, organisation) else redirect("verify:home")
            except services.Refused as refused:
                if bound is None:
                    messages.error(request, str(refused))
                    return redirect("verify:manage", organisation.public_id)
                bound.add_error(None, str(refused))
        if action not in shown:   # a button: there is no form to draw again
            messages.error(request, " ".join(bound.non_field_errors()) or "There is nobody like that here any more.")
            return redirect("verify:manage", organisation.public_id)
        shown[action] = bound
        organisation.refresh_from_db()
    return render(request, "verify/manage.html", {**managed(request, organisation), "forms": shown})


def managed(request, organisation: Organisation) -> dict:
    """What whoever acts for it sees of it: here, and in the application (api/verify.py)."""
    acting = list(organisation.representatives.filter(ended_at__isnull=True))
    names = {user.pk: user.display_name for user in get_user_model().objects.filter(pk__in=[row.account for row in acting])}
    mine = next((row for row in acting if row.account == request.user.pk), None)
    return {
        "organisation": organisation, "confirmed": organisation.confirmed, "domain": organisation.proof(Proof.DOMAIN), "vat": organisation.proof(Proof.VAT),
        "domain_shown": domains.shown(organisation.domain), "domain_line": domains.line(organisation), "domain_path": domains.PATH,
        "people": [{"row": row, "name": names.get(row.account, "an account that is closed"), "me": row.account == request.user.pk} for row in acting],
        "may_manage": mine is not None and mine.basis in Representative.CHECKED, "mine": mine, "invited": organisation.invitations.all()}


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
