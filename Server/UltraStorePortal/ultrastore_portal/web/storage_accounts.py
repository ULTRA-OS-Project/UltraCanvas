"""The operator's pages for the accounts' cloud storage: who keeps how much
(/operator/storage/accounts/), and what is decided for one of them
(/operator/storage/accounts/<id>/). The rules are storage/accounts.py's.
"""

from __future__ import annotations

from django.contrib import messages
from django.core.paginator import Paginator
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render

from ..accounts.models import User
from ..storage import accounts, files, services
from ..storage.models import StoredContent, size_text
from .utils import may, operator_required, refuse_role


@operator_required("people")
def operator_accounts(request):
    """Who keeps how much, the most first."""
    show, search = request.GET.get("show", ""), request.GET.get("search", "").strip()
    if show not in dict(accounts.SHOWN):
        show = ""
    return render(request, "operator/storage_accounts.html", {
        "page": Paginator(accounts.overview(show, search), 50).get_page(request.GET.get("page")), "shown": accounts.SHOWN,
        "show": show, "search": search})


CHANGES = {   # of one account: what the role must carry, what does it, what is said then
    "amount": ("money.manage", lambda user, given, actor: accounts.set_amount(user, given.get("gigabytes", ""), given.get("until", ""), given.get("why", ""), actor),
               "The account has this amount now."),
    "no_amount": ("money.manage", lambda user, given, actor: accounts.clear_amount(user, given.get("why", ""), actor), "The account has what everybody has."),
    "stop": ("reports.handle", lambda user, given, actor: accounts.stop(user, given.get("why", ""), actor), "Stopped: this account stores nothing new. It was told why."),
    "allow": ("reports.handle", lambda user, given, actor: accounts.allow(user, given.get("why", ""), actor), "This account stores new files again. It was told."),
}


@operator_required("people")
def operator_account(request, pk: int):
    """One account: what it keeps, what it may keep and why so much, and
    what the operator decides for it."""
    subject = get_object_or_404(User, pk=pk, erased_at__isnull=True)
    if request.method == "POST":
        if request.POST.get("action") not in CHANGES:
            raise Http404
        permission, change, done = CHANGES[request.POST["action"]]
        if not may(request, permission):
            return refuse_role(request)
        try:
            change(subject, request.POST, request.user)
            messages.success(request, done)
        except services.Refused as refused:
            messages.error(request, str(refused))
        return redirect("operator:storage_account", pk)
    usage = files.usage(subject)
    return render(request, "operator/storage_account.html", {
        "account": subject, "usage": usage, "kept": subject.stored_contents.filter(state=StoredContent.KEPT).count(), "decided": services.decided(subject),
        "percent": round(100 * usage.used / usage.limit) if usage.limit else None, "free": size_text(services.free_gigabytes()),
        "limit": size_text(services.limit_gigabytes(subject, purchases := services.purchases(subject))), "purchases": purchases,
        "history": accounts.history(subject)[:30]})
