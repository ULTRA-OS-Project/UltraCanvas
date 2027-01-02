"""The operator's pages for the accounts' cloud storage: who keeps how much
(/operator/storage/accounts/), and what is decided for one of them
(/operator/storage/accounts/<id>/). The rules are storage/accounts.py's.

An account opens here as it does in UltraAdminSupport (accounts/support.py):
with a reason, which the audit log keeps. The list of everybody who stores
something is for who reads the audit log as well - admins and auditors;
whoever helps people names one account by its exact address.
"""

from __future__ import annotations

import time

from django.contrib import messages
from django.core.paginator import Paginator
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render

from ..accounts import operators, support
from ..accounts.models import User
from ..storage import accounts, files, services
from ..storage.models import StoredContent, size_text
from .utils import may, operator_required, refuse_role

OPENED, OPENED_SECONDS = "operator_opened", 3600      # the accounts a browser opened with a reason, and for how long that holds


def _reads_all(user) -> bool:
    return operators.opens(user, "audit")


def _is_open(request, pk: int) -> bool:
    return time.time() - request.session.get(OPENED, {}).get(str(pk), 0) < OPENED_SECONDS


def _open(request, source: support.Source, subject: User) -> None:
    support.opened(request.user, source, subject)
    now = time.time()
    request.session[OPENED] = {**{pk: at for pk, at in request.session.get(OPENED, {}).items() if now - at < OPENED_SECONDS}, str(subject.pk): now}


@operator_required("people")
def operator_accounts(request):
    """Who keeps how much, the most first; or one account, by its address."""
    if request.method == "POST":
        try:
            source = support.source_of(request.user, support.REASON, "", request.POST.get("why", ""))
            subject = support.person_of(request.user, source, request.POST.get("email", "").strip() or "-")
        except support.Refused as refused:
            messages.error(request, str(refused))
            return redirect("operator:storage_accounts")
        _open(request, source, subject)
        return redirect("operator:storage_account", subject.pk)
    if not _reads_all(request.user):
        return render(request, "operator/storage_accounts.html", {"page": None})
    show, search = request.GET.get("show", ""), request.GET.get("search", "").strip()
    if show not in dict(accounts.SHOWN):
        show = ""
    return render(request, "operator/storage_accounts.html", {
        "page": Paginator(accounts.overview(show, search), 50).get_page(request.GET.get("page")), "shown": accounts.SHOWN,
        "show": show, "search": search})


CHANGES = {   # of one account: what it is among support's actions, what does it, what is said then
    "amount": (support.AMOUNT, lambda user, given, actor: accounts.set_amount(user, given.get("gigabytes", ""), given.get("until", ""), given.get("why", ""), actor),
               "The account has this amount now."),
    "no_amount": (support.AMOUNT, lambda user, given, actor: accounts.clear_amount(user, given.get("why", ""), actor), "The account has what everybody has."),
    "stop": (support.STOP, lambda user, given, actor: accounts.stop(user, given.get("why", ""), actor), "Stopped: this account stores nothing new. It was told why."),
    "allow": (support.ALLOW, lambda user, given, actor: accounts.allow(user, given.get("why", ""), actor), "This account stores new files again. It was told."),
}


@operator_required("people")
def operator_account(request, pk: int):
    """One account: what it keeps, what it may keep and why so much, and
    what the operator decides for it."""
    subject = get_object_or_404(User, pk=pk, erased_at__isnull=True)
    if not _is_open(request, subject.pk):
        if not _reads_all(request.user):
            messages.error(request, "Say why you open an account.")
            return redirect("operator:storage_accounts")
        _open(request, support.Source("storage"), subject)
    if request.method == "POST":
        if request.POST.get("action") not in CHANGES:
            raise Http404
        action, change, done = CHANGES[request.POST["action"]]
        if not may(request, support.ACTIONS[action]):
            return refuse_role(request)
        try:
            support.check(request.user, support.Source(support.REASON), subject, action)
            change(subject, request.POST, request.user)
            messages.success(request, done)
        except (services.Refused, support.Refused) as refused:
            messages.error(request, str(refused))
        return redirect("operator:storage_account", pk)
    usage = files.usage(subject)
    return render(request, "operator/storage_account.html", {
        "account": subject, "usage": usage, "kept": subject.stored_contents.filter(state=StoredContent.KEPT).count(), "decided": services.decided(subject),
        "percent": round(100 * usage.used / usage.limit) if usage.limit else None, "free": size_text(services.free_gigabytes()),
        "limit": size_text(services.limit_gigabytes(subject, purchases := services.purchases(subject))), "purchases": purchases,
        "history": accounts.history(subject)[:30]})
