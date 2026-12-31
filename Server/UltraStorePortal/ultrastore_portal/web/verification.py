"""The console's *Verification*: a publisher's owner says which confirmed
organisation the publisher is, or that it is a person whose identity was
checked (store/verification.py). The check itself is UltraVerify's
(web/verify.py).

Version: 0.1.0
"""

from __future__ import annotations

from django.conf import settings
from django.contrib import messages
from django.http import Http404
from django.shortcuts import redirect, render

from ..identity import hosts
from ..store import verification
from ..store.models import PublisherMember
from ..verify import services as verify
from .utils import publisher_required


@publisher_required(approved=False, roles=(PublisherMember.OWNER,))
def page(request):
    if not settings.VERIFY:
        raise Http404
    publisher = request.publisher
    if request.method == "POST":
        try:
            if request.POST.get("action") == "drop":
                verification.drop(publisher, request.user)
                messages.success(request, "The publisher points at nobody now.")
            else:
                verification.choose(publisher, request.user, request.POST.get("what", ""), shown=request.POST.get("shown") == "on")
                messages.success(request, "Saved.")
        except verify.Refused as refused:
            messages.error(request, str(refused))
        return redirect("console:verification")
    person = verification.is_person(publisher)
    return render(request, "console/verification.html", {
        "publisher": publisher, "organisation": verification.organisation_of(publisher), "person": person, "verified": verification.verified(publisher),
        "mine": verify.acts_for(request.user.pk), "identified": verify.identified(request.user.pk), "running": verify.running(request.user.pk),
        "due": verification.due(), "overdue": verification.overdue(publisher), "verify_url": hosts.verify_url("home"), "new_url": hosts.verify_url("new")})
