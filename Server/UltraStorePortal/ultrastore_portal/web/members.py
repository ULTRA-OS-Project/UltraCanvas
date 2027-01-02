"""The console's People page: who works for the publisher, and the page an
invitation's link opens (store/members.py has the rules).

    /console/people/          the members with their roles, the invitations that wait,
                              and for an owner: invite, change a role, take somebody off
    /console/join/<token>/    the mailed invitation: a yes, by the person it went to
"""

from __future__ import annotations

from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.http import Http404
from django.shortcuts import redirect, render
from django.views.decorators.cache import never_cache

from ..accounts import addresses
from ..store import members
from ..store.models import PublisherMember
from ..store.services import membership_of


@never_cache
@login_required
def people(request):
    """Every member sees who the others are; an owner changes it. Of a
    publisher and of an advertiser without a shop alike, once the store
    accepted it."""
    membership = membership_of(request.user)
    if membership is None:
        return redirect("console:apply")
    if not members.open_to_people(membership.publisher):
        return redirect("console:home")
    publisher, owner = membership.publisher, membership.role == PublisherMember.OWNER
    if request.method == "POST":
        action = request.POST.get("action", "")
        try:
            if action == "invite":
                row = members.invite(publisher, request.POST.get("email", ""), request.POST.get("role", ""), request.user)
                messages.success(request, f"The invitation is on its way to {row.email}. It is good for {row.DAYS} days.")
            elif action == "withdraw":
                members.withdraw(publisher, request.POST.get("invitation"), request.user)
                messages.success(request, "The invitation is withdrawn: its link opens nothing any more.")
            elif action == "role":
                subject = members.set_role(publisher, request.POST.get("member"), request.POST.get("role", ""), request.user)
                messages.success(request, f"{subject.user.display_name} is {members.ROLE_NAMES[subject.role]} now.")
            elif action == "remove":
                members.remove(publisher, request.POST.get("member"), request.user)
                messages.success(request, "They no longer work for the publisher here.")
            else:
                raise members.Refused("Nothing was chosen.")
        except members.Refused as refused:
            messages.error(request, str(refused))
        return redirect("console:people")
    return render(request, "console/people.html", {
        "members": members.members(publisher), "waiting": members.waiting(publisher) if owner else [], "owner": owner,
        "roles": [{"role": role, "name": name, "about": members.ABOUT[role]} for role, name in PublisherMember.ROLES],
        "days": members.PublisherInvitation.DAYS})


@never_cache
@login_required
def join(request, token: str):
    """The mailed invitation: a yes, by the person it went to."""
    invitation = members.invitation_of(token)
    if invitation is None:
        raise Http404
    if request.method == "POST":
        try:
            members.accept(invitation, request.user)
            messages.success(request, f"Welcome. You work for {invitation.publisher.name} now.")
            return redirect("console:home")
        except members.Refused as refused:
            messages.error(request, str(refused))
            return redirect("console:join", token)
    return render(request, "console/join.html", {
        "invitation": invitation, "right": addresses.same(request.user.email, invitation.email),
        "role": members.ROLE_NAMES[invitation.role], "about": members.ABOUT[invitation.role]})
