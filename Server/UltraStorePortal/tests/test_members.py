"""A publisher's people, through the console's People page: an owner
invites, the person says yes with the account the mail went to, and roles
are changed and people taken off by an owner and nobody else."""

from __future__ import annotations

import re

from django.core import mail
from django.test import Client as Browser
from django.utils import timezone

from ultrastore_portal.store import members
from ultrastore_portal.store.models import AuditEntry, PublisherInvitation, PublisherMember

from .test_portal import PASSWORD, PortalCase, User


class MembersCase(PortalCase):
    def setUp(self):
        super().setUp()
        self.acme = self.make_publisher()                      # dev@example.org owns it
        self.owner = User.objects.get(email="dev@example.org")
        self.sign_in("dev@example.org")

    def person(self, email, name="Pat") -> User:
        return User.objects.create_user(email, PASSWORD, name=name, email_verified=True)

    def invite(self, email, role="marketing"):
        return self.post("/console/people/", {"action": "invite", "email": email, "role": role}, follow=True)

    def link(self) -> str:
        return re.search(r"/console/join/[^\s/]+/", mail.outbox[-1].body).group()

    def browser(self, email) -> Browser:
        one = Browser()
        self.assertTrue(one.login(email=email, password=PASSWORD))
        return one

    def role_of(self, email) -> str | None:
        return PublisherMember.objects.filter(publisher=self.acme, user__email=email).values_list("role", flat=True).first()


class InvitationTests(MembersCase):
    def test_an_owner_invites_and_the_person_says_yes(self):
        pat = self.person("pat@example.org")
        mail.outbox.clear()
        page = self.invite("Pat@Example.org", "marketing")
        self.assertContains(page, "The invitation is on its way to pat@example.org")
        self.assertContains(page, "Invitations that wait for a yes")
        sent = mail.outbox[-1]
        self.assertEqual((sent.to, sent.subject), (["pat@example.org"], "UltraStore: work with Acme"))
        self.assertIn("as\nMarketing", sent.body)
        self.assertIn("Sign in with the account of this address", sent.body)
        self.assertIsNone(self.role_of("pat@example.org"))      # invited is not added: nothing happens without the yes
        theirs = self.browser("pat@example.org")
        page = theirs.get(self.link())
        self.assertContains(page, "Work with Acme")
        self.assertContains(page, "Runs the advertising campaigns")
        self.assertRedirects(theirs.post(self.link()), "/console/", fetch_redirect_response=False)
        self.assertEqual(self.role_of("pat@example.org"), "marketing")
        self.assertEqual(PublisherInvitation.objects.get().accepted is not None, True)
        self.assertEqual(theirs.get(self.link()).status_code, 404)   # good once
        self.assertEqual(set(AuditEntry.objects.filter(action__startswith="publisher.").values_list("action", flat=True))
                         >= {"publisher.invite", "publisher.join"}, True)
        self.assertNotIn("pat@example.org", str(list(AuditEntry.objects.filter(action="publisher.invite").values_list("detail", flat=True))))
        # Everyone who works there sees who the others are; only an owner sees the forms.
        page = theirs.get("/console/people/")
        self.assertContains(page, "dev@example.org")
        self.assertNotContains(page, "Invite somebody")
        self.assertEqual(theirs.post("/console/people/", {"action": "invite", "email": "x@example.org", "role": "owner"}, follow=True).context["members"].__len__(), 2)
        self.assertFalse(PublisherInvitation.objects.filter(email="x@example.org").exists())
        self.assertEqual(pat.memberships.count(), 1)

    def test_somebody_without_an_account_is_told_to_make_one_first(self):
        mail.outbox.clear()
        self.invite("new@example.org", "developer")
        self.assertIn("You need an account with this address first", mail.outbox[-1].body)
        link = self.link()
        self.assertEqual(Browser().get(link).status_code, 302)   # the link asks for a sign-in, and tells a stranger nothing
        self.person("new@example.org")
        theirs = self.browser("new@example.org")
        theirs.post(link)
        self.assertEqual(self.role_of("new@example.org"), "developer")

    def test_the_link_is_for_the_address_it_went_to(self):
        self.person("pat@example.org")
        self.person("eve@example.org", "Eve")
        self.invite("pat@example.org")
        link = self.link()
        eve = self.browser("eve@example.org")
        self.assertContains(eve.get(link), "The invitation went to pat@example.org")
        self.assertContains(eve.post(link, follow=True), "Sign in with that account")
        self.assertIsNone(self.role_of("eve@example.org"))
        # An address that is not proven is nobody's yet.
        User.objects.filter(email="pat@example.org").update(email_verified=False)
        members_before = PublisherMember.objects.count()
        with self.assertRaises(members.Refused):
            members.accept(PublisherInvitation.objects.get(), User.objects.get(email="pat@example.org"))
        self.assertEqual(PublisherMember.objects.count(), members_before)
        self.assertEqual(Browser().get("/console/join/nonsense/").status_code, 302)
        self.assertEqual(eve.get("/console/join/nonsense/").status_code, 404)

    def test_what_an_invitation_may_not_be(self):
        self.assertContains(self.invite("not-an-address"), "That is not an email address")
        self.assertContains(self.invite("pat@example.org", "emperor"), "There is no such role")
        self.assertContains(self.invite("dev@example.org", "developer"), "works for the publisher already")
        self.assertEqual(PublisherInvitation.objects.count(), 0)
        # Asked twice, the first link opens nothing: the second is the one that counts.
        self.person("pat@example.org")
        self.invite("pat@example.org", "analyst")
        first = self.link()
        self.invite("pat@example.org", "billing")
        theirs = self.browser("pat@example.org")
        self.assertEqual(theirs.get(first).status_code, 404)
        theirs.post(self.link())
        self.assertEqual(self.role_of("pat@example.org"), "billing")
        # An account works for one publisher.
        other = self.make_publisher("other@example.org", "zeta")
        members.invite(other, "pat@example.org", "developer", User.objects.get(email="other@example.org"))
        with self.captureOnCommitCallbacks(execute=True):
            pass
        invitation = PublisherInvitation.objects.filter(publisher=other).get()
        with self.assertRaises(members.Refused) as refused:
            members.accept(invitation, User.objects.get(email="pat@example.org"))
        self.assertIn("works for Acme", str(refused.exception))

    def test_an_invitation_ends(self):
        self.person("pat@example.org")
        self.person("sam@example.org", "Sam")
        theirs = self.browser("pat@example.org")
        # Withdrawn by the owner.
        self.invite("pat@example.org")
        link = self.link()
        self.post("/console/people/", {"action": "withdraw", "invitation": PublisherInvitation.objects.get().pk})
        self.assertEqual(theirs.get(link).status_code, 404)
        self.assertContains(self.post("/console/people/", {"action": "withdraw", "invitation": 999}, follow=True), "no such invitation")
        # Too old.
        self.invite("pat@example.org")
        link = self.link()
        PublisherInvitation.objects.filter(withdrawn__isnull=True).update(created=timezone.now() - timezone.timedelta(days=8))
        self.assertEqual(theirs.get(link).status_code, 404)
        self.assertNotContains(self.client.get("/console/people/"), "Invitations that wait")
        # Worth what its sender may say today: sent by someone who is no owner any more, it opens nothing.
        self.invite("sam@example.org", "owner")
        self.browser("sam@example.org").post(self.link())
        self.invite("pat@example.org")
        link = self.link()
        sam = self.browser("sam@example.org")
        mine = PublisherMember.objects.get(publisher=self.acme, user=self.owner)
        sam.post("/console/people/", {"action": "role", "member": mine.pk, "role": "developer"})
        self.assertEqual(self.role_of("dev@example.org"), "developer")
        self.assertEqual(theirs.get(link).status_code, 404)


class RoleTests(MembersCase):
    def setUp(self):
        super().setUp()
        self.pat = self.person("pat@example.org")
        self.member = PublisherMember.objects.create(publisher=self.acme, user=self.pat, role="marketing")
        self.mine = PublisherMember.objects.get(publisher=self.acme, user=self.owner)

    def test_an_owner_changes_a_role_and_takes_somebody_off(self):
        page = self.post("/console/people/", {"action": "role", "member": self.member.pk, "role": "billing"}, follow=True)
        self.assertContains(page, "Pat is Billing now")
        self.assertEqual(self.role_of("pat@example.org"), "billing")
        self.assertContains(self.post("/console/people/", {"action": "role", "member": self.member.pk, "role": "emperor"}, follow=True), "no such role")
        theirs = self.browser("pat@example.org")
        self.assertEqual(theirs.get("/promote/").status_code in (200, 404), True)
        self.post("/console/people/", {"action": "remove", "member": self.member.pk})
        self.assertIsNone(self.role_of("pat@example.org"))
        self.assertRedirects(theirs.get("/console/people/"), "/console/apply/", fetch_redirect_response=False)   # no longer one of its people
        self.assertTrue(User.objects.filter(email="pat@example.org", is_active=True).exists())                  # the account is theirs as before
        actions = set(AuditEntry.objects.values_list("action", flat=True))
        self.assertTrue({"publisher.member.role", "publisher.member.remove"} <= actions)

    def test_nobody_changes_their_own_role_so_one_owner_always_stays(self):
        for action in ("role", "remove"):
            page = self.post("/console/people/", {"action": action, "member": self.mine.pk, "role": "developer"}, follow=True)
            self.assertContains(page, "Nobody changes their own role or takes themselves off")
        self.assertEqual(self.role_of("dev@example.org"), "owner")
        # Somebody of another publisher is nobody here.
        other = self.make_publisher("other@example.org", "zeta")
        theirs = PublisherMember.objects.get(publisher=other)
        self.assertContains(self.post("/console/people/", {"action": "remove", "member": theirs.pk}, follow=True), "does not work for the publisher")
        self.assertTrue(PublisherMember.objects.filter(pk=theirs.pk).exists())
        self.assertContains(self.post("/console/people/", {"action": "remove", "member": "x"}, follow=True), "does not work for the publisher")

    def test_only_an_owner_says_who(self):
        theirs = self.browser("pat@example.org")
        for fields in ({"action": "invite", "email": "eve@example.org", "role": "owner"}, {"action": "role", "member": self.member.pk, "role": "owner"},
                       {"action": "remove", "member": self.mine.pk}, {"action": "withdraw", "invitation": 1}):
            self.assertContains(theirs.post("/console/people/", fields, follow=True), "Who works for a publisher is its owner")
        self.assertEqual((self.role_of("pat@example.org"), self.role_of("dev@example.org"), PublisherInvitation.objects.count()), ("marketing", "owner", 0))
        # A second owner is an owner: they may change the first, who then says nothing any more.
        self.post("/console/people/", {"action": "role", "member": self.member.pk, "role": "owner"})
        theirs.post("/console/people/", {"action": "role", "member": self.mine.pk, "role": "analyst"})
        self.assertEqual(self.role_of("dev@example.org"), "analyst")
        self.assertContains(self.post("/console/people/", {"action": "remove", "member": self.member.pk}, follow=True), "Who works for a publisher is its owner")
        self.assertEqual(PublisherMember.objects.filter(publisher=self.acme, role="owner").count(), 1)

    def test_a_publisher_the_store_has_not_accepted_invites_nobody(self):
        waiting = self.make_publisher("new@example.org", "newco", approve=False)
        with self.assertRaises(members.Refused):
            members.invite(waiting, "pat2@example.org", "developer", User.objects.get(email="new@example.org"))
        theirs = self.browser("new@example.org")
        self.assertRedirects(theirs.get("/console/people/"), "/console/", fetch_redirect_response=False)
        # Suspended since, an invitation that was sent opens nothing.
        self.person("sam@example.org", "Sam")
        self.invite("sam@example.org")
        link = self.link()
        type(self.acme).objects.filter(pk=self.acme.pk).update(state="suspended")
        self.assertEqual(self.browser("sam@example.org").get(link).status_code, 404)

    def test_an_advertiser_without_a_shop_has_people_too(self):
        type(self.acme).objects.filter(pk=self.acme.pk).update(advertiser_only=True)
        page = self.client.get("/console/people/")
        self.assertContains(page, "Invite somebody")
        self.person("sam@example.org", "Sam")
        self.invite("sam@example.org", "billing")
        self.browser("sam@example.org").post(self.link())
        self.assertEqual(self.role_of("sam@example.org"), "billing")
