"""The operators themselves: who is one and in which roles (the Staff page),
saying yes to an invitation, and an operator's own page - the name people
read, the second factor, where they are signed in. What is allowed is
decided in accounts/staff.py.
"""

from __future__ import annotations

from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.views.decorators.cache import never_cache

from ..accounts import staff, two_factor
from ..accounts.models import User
from ..accounts.roles import ABOUT, AREAS, opened
from ..identity import sessions
from .utils import ANY, operator_required


def _roles_table() -> list[dict]:
    """What each role opens, as the page explains it."""
    return [{"role": role, "about": about, "opens": [AREAS[area] for area in opened([role])]} for role, about in ABOUT.items()]


@operator_required("staff", to="staff.manage")
def operators(request):
    """Everybody who is an operator; inviting somebody, other roles, an
    invitation taken back."""
    if request.method == "POST":
        action, pk = request.POST.get("action", ""), request.POST.get("pk", "")
        pk = int(pk) if pk.isdecimal() else 0
        try:
            if action == "invite":
                row = staff.invite(request.POST.get("email", ""), request.POST.getlist("roles"), request.user)
                messages.success(request, f"The invitation is on its way to {row.email}.")
            elif action == "withdraw":
                staff.withdraw(pk, request.user)
                messages.success(request, "The invitation is taken back.")
            elif action == "roles":
                subject = staff.set_roles(pk, request.POST.getlist("roles"), request.user)
                messages.success(request, f"{subject.email}: {subject.role or 'no operator any more'}.")
            else:
                raise staff.Refused("Nothing was chosen.")
        except staff.Refused as refused:
            messages.error(request, str(refused))
        return redirect("operator:staff")
    return render(request, "operator/staff.html", {"members": staff.members(), "invitations": staff.waiting_invitations(), "roles": _roles_table()})


@operator_required("staff", to="staff.manage")
def operator(request, pk: int):
    """One operator: the name people read, and where they are signed in."""
    subject = get_object_or_404(User, pk=pk, is_staff=True)
    return _show(request, subject, "operator:staff_member", (pk,))


@never_cache
@operator_required(ANY)
def me(request):
    """The same of one's own."""
    return _show(request, request.user, "operator:me", ())


def _show(request, subject, name: str, args: tuple):
    if request.method == "POST":
        action = request.POST.get("action", "")
        try:
            if action == "name":
                staff.set_shown_name(subject, request.POST.get("name", ""), request.user)
                messages.success(request, "Saved.")
            elif action == "end" and request.POST.get("pk", "").isdecimal():
                staff.end_application(subject, int(request.POST["pk"]), request.user)
                messages.success(request, "Signed out there.")
            elif action == "end_all":
                own = subject.pk == request.user.pk
                staff.end_everywhere(subject, keep_sid=request.session.get(sessions.SID, "") if own else "")
                staff._audit(request.user, "account.signed_out_everywhere", subject)
                messages.success(request, "Signed out everywhere else." if own else "Signed out everywhere.")
            else:
                raise staff.Refused("Nothing was chosen.")
        except staff.Refused as refused:
            messages.error(request, str(refused))
        return redirect(name, *args)
    return render(request, "operator/staff_member.html", {
        "subject": subject, "own": subject.pk == request.user.pk, "factor": two_factor.is_on(subject), "signed_in": staff.sign_ins(subject),
        "opens": [AREAS[area] for area in opened(subject.roles)], "sid": request.session.get(sessions.SID, "")})


@never_cache
@login_required
def join(request, token: str):
    """The mailed invitation: a yes, by the person it went to."""
    invitation = staff.invitation_of(token)
    if invitation is None:
        raise Http404
    right = request.user.email == invitation.email
    if request.method == "POST":
        try:
            staff.accept(invitation, request.user)
            messages.success(request, "Welcome to the team.")
            return redirect("operator:me")
        except staff.Refused as refused:
            messages.error(request, str(refused))
            return redirect("operator:join", token)
    return render(request, "operator/join.html", {"invitation": invitation, "right": right,
                                                  "roles": [{"role": role, "about": ABOUT[role]} for role in invitation.roles if role in ABOUT]})
