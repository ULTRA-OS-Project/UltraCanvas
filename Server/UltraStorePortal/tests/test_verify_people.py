"""UltraVerify for people (phase 2): identity and age for everybody, what a
service is told and what it is not, the code to show, the phone number, the
mark beside a name, and the daily proof that no picture is left.

The acceptance rules of Docs/Research/UltraVerifyDesignProposal.md, 10, are
the tests whose names say them."""

from __future__ import annotations

import base64
import datetime as dt
import io
import json
import os
import time
from unittest import mock
from urllib.parse import parse_qs, urlsplit

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from django.contrib.auth import get_user_model
from django.core import mail
from django.core.files.uploadedfile import SimpleUploadedFile
from django.core.management import CommandError, call_command
from django.test import Client, override_settings
from django.utils import timezone
from PIL import Image

from ultrastore_portal import texts
from ultrastore_portal.accounts import closure
from ultrastore_portal.identity import provider
from ultrastore_portal.identity.models import Client as Service
from ultrastore_portal.identity.models import Consent, Grant
from ultrastore_portal.store import upkeep
from ultrastore_portal.store.models import AuditEntry
from ultrastore_portal.verify import constants, names, people, services, show, told
from ultrastore_portal.verify.methods import document as papers
from ultrastore_portal.verify.methods.picture import clean
from ultrastore_portal.verify.models import Call, Case, Disclosure, Evidence, Mark, PhoneCode, Proof

from .test_identity import VERIFIER, challenge
from .test_verify import ENTRY, STORE, VerifyCase

User = get_user_model()
CALLBACK = "https://shop.example/callback"


def picture(size=(1200, 800), kind: str = "JPEG", colour="white", **more) -> bytes:
    out = io.BytesIO()
    Image.new("RGB", size, colour).save(out, kind, **more)
    return out.getvalue()


def born(years: int, days: int = 0) -> dt.date:
    """The birthday of somebody who turned `years` so many days ago."""
    today = timezone.localdate()
    try:
        return today.replace(year=today.year - years) - dt.timedelta(days=days)
    except ValueError:
        return dt.date(today.year - years, 2, 28) - dt.timedelta(days=days)


class PeopleCase(VerifyCase):
    def checked(self, user=None, birthday=dt.date(1980, 5, 17), way: str = Case.CALL, name: str = "Dana Maria Beispiel", **more) -> Proof:
        """Somebody's own check, from asking for it to what was written down."""
        user = user or self.dana
        with self.committed():
            case = services.ask_for_identity(user, way)
        if way == Case.CALL:
            return self.meet(case, name=name, birthday=birthday, **more)
        with self.committed():
            services.send_picture(case, user, SimpleUploadedFile("id.jpg", picture()))
        return self.looked(case, birthday=birthday, name=name, **more)

    def looked(self, case, birthday=dt.date(1980, 5, 17), name="Dana Maria Beispiel", before="", expires=None) -> Proof:
        first, _, surname = name.rpartition(" ")
        with self.committed():
            return services.record_picture(case, self.vera, first=first, surname=surname, birthday=birthday, document="id_card", country="DE", before=before,
                                           expires=expires or timezone.localdate() + dt.timedelta(days=900))

    def files(self) -> list[str]:
        folder = self.folder / "verify"
        return sorted(path.name for path in folder.iterdir()) if folder.is_dir() else []


class IdentityTests(PeopleCase):
    """A name and an age, from one check, for everybody from sixteen."""

    def test_one_check_gives_the_identity_and_the_age(self):
        proof = self.checked()
        self.assertEqual((proof.kind, proof.strength, proof.method), (Proof.IDENTITY, Proof.MET, "call"))
        age = services.age_proof(self.dana.pk)
        self.assertEqual((age.facts, age.strength, age.valid_until, age.sealed, age.person_hash), ({"over": 18}, Proof.MET, None, "", ""))
        self.assertEqual(Case.objects.get().state, Case.CONFIRMED)

    def test_a_picture_is_seen_and_a_call_is_met(self):
        proof = self.checked(way=Case.PICTURE)
        self.assertEqual((proof.strength, services.age_proof(self.dana.pk).strength), (Proof.SEEN, Proof.SEEN))
        # Seen is not enough to act for an organisation, and a call makes more of it.
        self.assertIsNone(services.identity_of(self.dana.pk))
        self.refused("checked already", services.ask_for_identity, self.dana, Case.PICTURE)
        better = self.checked()
        self.assertEqual((better.strength, services.age_proof(self.dana.pk).strength), (Proof.MET, Proof.MET))
        self.assertEqual(Proof.objects.filter(account=self.dana.pk).count(), 2)
        self.refused("checked already", services.ask_for_identity, self.dana, Case.PICTURE)

    def test_nobody_under_sixteen_is_checked(self):
        for way in (Case.CALL, Case.PICTURE):
            with self.assertRaisesRegex(services.Refused, "nobody who is younger than 16"):
                self.checked(birthday=born(16, -1), way=way)
            self.assertFalse(Proof.objects.exists())
            services.take_back(Case.objects.get(state__in=Case.OPEN), self.dana)
        self.assertEqual(Evidence.objects.count(), 0)
        self.checked(birthday=born(16))
        self.assertEqual(services.age_over(self.dana.pk), 16)

    def test_sixteen_is_enough_for_oneself_and_not_for_an_organisation(self):
        self.checked(birthday=born(17))
        self.assertIsNone(services.identity_of(self.dana.pk))
        self.assertFalse(services.identified(self.dana.pk))
        case = self.ask()
        self.assertIn("call", services.todo(case).applicant)
        with self.assertRaisesRegex(services.Refused, "is 18 or older"):
            self.meet(case, name="Dana Maria Beispiel", birthday=born(17))

    def test_people_get_older(self):
        self.checked(birthday=born(17, 200))
        self.assertEqual(services.age_over(self.dana.pk), 16)
        self.later(200)
        self.assertEqual(services.age_over(self.dana.pk), 18)
        # And stay it: the document is over, the birthday gone, the age still true.
        self.later(3000)
        self.assertIsNone(services.checked(self.dana.pk))
        with self.committed():
            services.withdraw_identity(self.dana)
        self.assertEqual(services.age_over(self.dana.pk), 18)

    def test_another_person_at_the_same_account_takes_everything_over(self):
        self.checked()
        self.dana.name = "Dana Beispiel"
        self.dana.save()
        people.show_mark(self.dana)
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() + dt.timedelta(days=5))
        with self.committed():
            case = services.ask_for_identity(self.dana)
        self.meet(case, name="Eve Fremd", birthday=born(16), before=services.OTHER)
        self.assertEqual((services.age_over(self.dana.pk), Mark.objects.count()), (16, 0))

    def over(self) -> None:
        """The document of the check has run out: another one may be asked for."""
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))

    def test_a_birthday_put_right_makes_younger_as_well(self):
        self.checked(birthday=born(30))
        self.over()
        self.checked(birthday=born(17), before=services.SAME)
        self.assertEqual(services.age_over(self.dana.pk), 16)
        self.assertFalse(services.identified(self.dana.pk))

    def test_a_weaker_check_changes_nothing_of_a_stronger_ones_age(self):
        self.checked(birthday=born(30))
        self.over()
        self.checked(way=Case.PICTURE, birthday=born(17), before=services.SAME)
        age = services.age_proof(self.dana.pk)
        self.assertEqual((age.facts["over"], age.strength), (18, Proof.MET))

    def test_a_picture_makes_nobody_older_than_they_were_met(self):
        self.checked(birthday=born(17))
        self.over()
        self.checked(way=Case.PICTURE, birthday=born(40), before=services.SAME)
        age = services.age_proof(self.dana.pk)
        self.assertEqual((age.facts["over"], age.strength), (18, Proof.SEEN))     # what the picture says, for what a picture is worth
        self.assertIsNone(told.statement(self.dana.pk, "age_18", Proof.MET))

    def test_who_turned_eighteen_meanwhile_keeps_it_from_the_call(self):
        self.checked(birthday=born(17, 200))
        self.later(300)
        self.over()
        self.checked(way=Case.PICTURE, birthday=born(18, 100), before=services.SAME)
        age = services.age_proof(self.dana.pk)
        self.assertEqual((age.facts["over"], age.strength), (18, Proof.MET))

    def test_an_age_deleted_at_this_moment_is_no_error(self):
        self.checked(birthday=born(17, 200))
        self.later(200)
        real = services.opened_person

        def deleted_meanwhile(proof):
            Proof.objects.filter(kind=Proof.AGE).delete()
            return real(proof)

        with mock.patch.object(services, "opened_person", deleted_meanwhile):
            services.age_proof(self.dana.pk)
        self.assertEqual(services.age_over(self.dana.pk), 0)

    def test_through_the_pages_with_a_picture(self):
        page = self.as_(self.dana).get("/verify/")
        self.assertContains(page, "Send a picture of your document")
        answer = self.do(self.dana, "/verify/identity/", {"way": "picture"})
        case = Case.objects.get()
        theirs, ours = f"/verify/case/{case.public_id}/", f"/operator/verify/{case.public_id}/"
        self.assertRedirects(answer, theirs)
        page = self.as_(self.dana).get(theirs)
        self.assertContains(page, 'data-stamp="Copy for UltraVerify, ')
        self.assertContains(page, "picture.js")
        self.assertNotContains(page, 'value="call"')
        self.assertContains(self.do(self.dana, theirs, {"action": "picture", "picture-file": SimpleUploadedFile("id.pdf", b"%PDF-1.4")}), "That is no picture we can open")
        self.do(self.dana, theirs, {"action": "picture", "picture-file": SimpleUploadedFile("id.png", picture(kind="PNG"))})
        self.assertEqual(self.state(case), Case.OPERATOR)
        paper = Evidence.objects.get()
        opened = self.do(self.vera, f"{ours}paper/{paper.pk}/")
        self.assertEqual(opened["Content-Type"], "image/jpeg")
        self.assertIn("sandbox", opened["Content-Security-Policy"])
        self.assertTrue(AuditEntry.objects.filter(action="verify.open_paper").exists())
        given = {"action": "looked", "looked-first": "Dana Maria", "looked-surname": "Beispiel", "looked-birthday": "1980-05-17", "looked-document": "id_card", "looked-country": "DE",
                 "looked-expires": (timezone.localdate() + dt.timedelta(days=900)).isoformat()}
        self.assertContains(self.do(self.vera, ours, given), "This field is required")
        self.do(self.vera, ours, {**given, "looked-seen": "on"})
        self.assertEqual((self.state(case), Evidence.objects.count(), self.files()), (Case.CONFIRMED, 0, []))
        self.assertIn("The picture is deleted", mail.outbox[-1].body)
        self.assertContains(self.as_(self.dana).get("/verify/"), "An operator looked at a picture of the document")

    def test_a_case_goes_one_way(self):
        with self.committed():
            case = services.ask_for_identity(self.dana, Case.CALL)
        self.refused("never ask for a picture", services.send_picture, case, self.dana, SimpleUploadedFile("id.jpg", picture()))
        self.refused("the other way", services.ask_for_identity, self.dana, Case.PICTURE)
        services.take_back(case, self.dana)
        case = services.ask_for_identity(self.dana, Case.PICTURE)
        self.refused("goes by a picture", services.ask_for_call, case, self.dana, "Tomorrow")
        self.refused("no picture to look at", services.record_picture, case, self.vera)
        self.refused("Only a verifier", services.record_picture, case, self.admin)
        organisation = self.ask(name="Suedholz AG", number="HRB 2")
        self.refused("never ask for a picture", services.send_picture, organisation, self.dana, SimpleUploadedFile("id.jpg", picture()))


class PictureTests(PeopleCase):
    """What arrives is made anew, and what was decided on is gone."""

    def test_nothing_but_the_picture_is_kept_of_a_picture(self):
        exif = Image.Exif()
        exif[0x010F], exif[0x0132] = "SECRETCAMERA", "2026:01:01 10:00:00"
        exif[0x0112] = 6    # held upright
        sent = picture((3000, 2000), exif=exif)
        self.assertIn(b"SECRETCAMERA", sent)
        kept = clean(sent, dt.date(2027, 1, 31))
        self.assertNotIn(b"SECRETCAMERA", kept)
        with Image.open(io.BytesIO(kept)) as made:
            self.assertEqual((made.format, len(made.getexif()), made.width), ("JPEG", 0, 1600))
            self.assertGreater(made.height, 2400)   # upright, with the line under it

    def test_what_is_no_picture_is_refused(self):
        with self.committed():
            case = services.ask_for_identity(self.dana, Case.PICTURE)
        for data, why in ((b"", "no picture"), (b"<svg/>", "no picture"), (picture(kind="GIF"), "no picture"), (picture()[:200], "no picture"), (picture((300, 900)), "too small"),
                          (picture((9000, 6000)), "too large")):
            self.refused(why, services.send_picture, case, self.dana, SimpleUploadedFile("id.jpg", data))
        self.refused("at most 10 MB", services.send_picture, case, self.dana, SimpleUploadedFile("id.jpg", b"x" * (10 * 1024 * 1024 + 1)))
        self.assertEqual((Evidence.objects.count(), self.files()), (0, []))

    def test_a_picture_takes_the_place_of_the_one_before(self):
        with self.committed():
            case = services.ask_for_identity(self.dana, Case.PICTURE)
            services.send_picture(case, self.dana, SimpleUploadedFile("id.jpg", picture()))
        first = self.files()
        with self.committed():
            services.ask(case, self.vera, "It is too dark.")
        self.assertEqual(self.state(case), Case.APPLICANT)
        with self.committed():
            services.send_picture(case, self.dana, SimpleUploadedFile("id.jpg", picture(colour="grey")))
        self.assertEqual((self.state(case), len(self.files()), Evidence.objects.count()), (Case.OPERATOR, 1, 1))
        self.assertNotEqual(self.files(), first)

    def test_after_a_decision_the_picture_is_gone_from_the_disk_and_from_the_database(self):
        for end in ("decided", "refused", "taken back"):
            user = self.person(f"{end.split()[0]}@example.org", "Kim")
            with self.committed():
                case = services.ask_for_identity(user, Case.PICTURE)
                services.send_picture(case, user, SimpleUploadedFile("id.jpg", picture()))
            self.assertEqual((len(self.files()), Evidence.objects.count()), (1, 1), end)
            if end == "decided":
                self.looked(case)
            else:
                with self.committed():
                    services.refuse(case, self.vera, "Not to be read.") if end == "refused" else services.take_back(case, user)
            self.assertEqual((self.files(), Evidence.objects.count()), ([], 0), end)

    def test_a_daily_job_proves_it_for_every_case_older_than_fourteen_days(self):
        with self.committed():
            case = services.ask_for_identity(self.dana, Case.PICTURE)
            services.send_picture(case, self.dana, SimpleUploadedFile("id.jpg", picture()))
        with self.committed():
            done = services.maintain()
        self.assertEqual((done["papers"], done["left"], len(self.files())), (0, 0, 1))
        self.later(15)
        with self.committed():
            done = services.maintain()
        self.assertEqual((done["papers"], self.files(), Evidence.objects.count(), self.state(case)), (1, [], 0, Case.APPLICANT))
        self.assertIn("your picture was deleted", mail.outbox[-1].subject)
        with self.committed():
            self.assertEqual(services.maintain()["left"], 0)
        said = AuditEntry.objects.filter(action="verify.papers_gone").order_by("-id").first()
        self.assertEqual(said.detail["left"], 0)

    def test_switched_off_a_picture_is_gone_in_time_as_well(self):
        with self.committed():
            case = services.ask_for_identity(self.dana, Case.PICTURE)
            services.send_picture(case, self.dana, SimpleUploadedFile("id.jpg", picture()))
        with override_settings(VERIFY=False):
            self.assertIn(("verify", "maintain"), upkeep.parts(upkeep.DAILY))
            with self.committed():
                call_command("verify", "maintain", stdout=io.StringIO())
            self.assertEqual(len(self.files()), 1)
            self.later(15)
            sent = len(mail.outbox)
            with self.committed():
                call_command("verify", "maintain", stdout=io.StringIO())
            self.assertEqual((self.files(), Evidence.objects.count(), len(mail.outbox)), ([], 0, sent))
            # And then there is nothing to do any more.
            self.assertNotIn(("verify", "maintain"), upkeep.parts(upkeep.DAILY))
            with self.assertRaisesRegex(CommandError, "is off"):
                call_command("verify", "maintain", stdout=io.StringIO())

    def test_what_cannot_be_deleted_is_said_until_it_is(self):
        folder = self.folder / "verify"
        folder.mkdir()
        (folder / "forgotten").mkdir()   # no file: unlink refuses it, as it does in a folder that is another user's
        os.utime(folder / "forgotten", (time.time() - 2 * 86400,) * 2)
        with self.committed(), self.assertLogs("ultrastore_portal.verify.services", "ERROR"):
            self.assertEqual(services.maintain()["left"], 1)
        self.assertTrue([line for line in services.missing() if "should be deleted" in line])
        self.assertContains(self.as_(self.vera).get("/operator/verify/"), "should be deleted")
        with self.assertRaisesRegex(CommandError, "should be deleted"), self.assertLogs("ultrastore_portal.verify.services", "ERROR"):
            call_command("verify", "maintain", stdout=io.StringIO())
        # A file of nobody's that can be deleted is.
        (folder / "forgotten").rmdir()
        (folder / "stray").write_bytes(b"x")
        os.utime(folder / "stray", (time.time() - 2 * 86400,) * 2)
        self.assertEqual(len(papers.unnamed()), 1)
        with self.committed():
            self.assertEqual(services.maintain()["left"], 0)
        self.assertEqual(self.files(), [])


class ScopeTests(PeopleCase):
    """What a service is told, which is a yes or nothing."""

    def setUp(self):
        super().setUp()
        override = override_settings(OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="")
        override.enable()
        self.addCleanup(override.disable)
        self.shop = self.service("ultrashop", "UltraShop")

    def service(self, client_id: str, name: str, **fields) -> Service:
        row = Service(client_id=client_id, name=name, **{"redirect_uris": CALLBACK, "kind": Service.PUBLIC, "trusted": True,
                                                         "scopes": "openid profile age_16 age_18 verified_name organisations offline_access", **fields})
        row.full_clean()
        row.save()
        return row

    def asks(self, user, scope: str, service=None, browser=None, **more):
        browser = browser or self.as_(user)
        params = {"response_type": "code", "client_id": (service or self.shop).client_id, "redirect_uri": CALLBACK, "scope": scope, "state": "s", "code_challenge": challenge(),
                  "code_challenge_method": "S256", **more}
        return browser, browser.get("/oauth/authorize", params)

    def answer(self, user, scope: str, tell=None, service=None, **more) -> dict:
        """Everything a service gets to see: how the person comes back, the
        tokens, the userinfo - without what differs each time."""
        service = service or self.shop
        browser, page = self.asks(user, scope, service, **more)
        if page.status_code == 200:
            tell = scope.split() if tell is None else tell
            page = browser.post("/oauth/authorize/decide", {"request": page.context["key"], "decision": "allow", "tell": tell})
        self.assertEqual(page.status_code, 302, page.content[:400])
        back = {key: values[0] for key, values in parse_qs(urlsplit(page["Location"]).query).items()}
        code = back.pop("code", None)
        if code is None:
            return {"back": back}
        tokens = Client().post("/oauth/token", {"grant_type": "authorization_code", "code": code, "redirect_uri": CALLBACK, "code_verifier": VERIFIER, "client_id": service.client_id}).json()
        self.access, self.refresh = tokens.pop("access_token"), tokens.pop("refresh_token", "")
        claims = json.loads(base64.urlsafe_b64decode(tokens.pop("id_token").split(".")[1] + "=="))
        claims = {key: value for key, value in claims.items() if key not in ("iat", "exp", "auth_time", "at_hash", "sid", "sub")}
        return {"back": back, "tokens": tokens, "claims": claims, "info": self.info()}

    def info(self) -> dict:
        found = Client().get("/oauth/userinfo", headers={"Authorization": "Bearer " + self.access}).json()
        found.pop("sub", None)
        return found

    def test_the_answer_is_the_standards(self):
        proof = self.checked()
        said = self.answer(self.dana, "openid age_18")
        at = services.age_proof(self.dana.pk).at.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        expected = {"verification": {"trust_framework": "ultraverify", "assurance_level": "met", "time": at}, "claims": {"age_over_18": True}}
        self.assertEqual(said["info"], {"verified_claims": expected})
        # The token is the service's to keep, and travels in the address when it signs somebody out: nothing of it is in there.
        self.assertNotIn("verified_claims", said["claims"])
        self.assertEqual(said["tokens"]["scope"], "openid age_18")
        self.assertNotIn(str(proof.person_hash), json.dumps(said))
        document = Client().get("/.well-known/openid-configuration").json()
        self.assertEqual((document["verified_claims_supported"], document["trust_frameworks_supported"], document["ultraos_verify_api"]), (True, ["ultraverify"], STORE + "/v1/verify"))
        self.assertIn("age_18", document["scopes_supported"])

    def test_a_service_gets_the_same_answer_for_seventeen_and_for_nobody_checked(self):
        young, unknown, unwilling, seen = (self.person(f"{name}@example.org", "Kim") for name in ("young", "unknown", "unwilling", "seen"))
        self.checked(young, birthday=born(17))
        self.checked(unwilling)
        self.checked(seen, way=Case.PICTURE)   # weaker than the service accepts
        told_of = [self.answer(young, "openid profile age_18"), self.answer(unknown, "openid profile age_18"), self.answer(unwilling, "openid profile age_18", tell=[]),
                   self.answer(seen, "openid profile age_18")]
        for other in told_of[1:]:
            self.assertEqual(told_of[0], other)
        self.assertNotIn("verified_claims", json.dumps(told_of[0]))
        self.assertEqual(told_of[0]["tokens"]["scope"], "openid profile")
        # Nor does asking without a page tell them apart, nor asking again.
        for user in (young, unknown, unwilling, seen):
            self.assertEqual(self.answer(user, "openid profile age_18", prompt="none")["back"]["error"], "consent_required")
        # The way the person's own page looks at it is another matter.
        _, page = self.asks(young, "openid age_18")
        self.assertContains(page, "UltraVerify cannot confirm this today")
        self.assertContains(page, "disabled")
        # And what could not be said cannot be ticked by hand either.
        self.assertEqual(Disclosure.objects.count(), 0)
        self.assertEqual({row.scope for row in Consent.objects.all()}, {"openid profile"})

    def test_our_own_services_ask_as_well_and_each_statement_has_its_box(self):
        self.checked()
        browser, page = self.asks(self.dana, "openid age_18 verified_name")
        self.assertEqual(page.status_code, 200)
        self.assertContains(page, "Dana Maria Beispiel")
        self.assertNotContains(page, " checked>")
        said = self.answer(self.dana, "openid age_18 verified_name", tell=["verified_name"])
        self.assertEqual(said["info"]["verified_claims"]["claims"], {"name": "Dana Maria Beispiel", "given_name": "Dana Maria", "family_name": "Beispiel"})
        # Said yes to, it is not asked again; the other one is.
        self.assertEqual(self.asks(self.dana, "openid verified_name")[1].status_code, 302)
        self.assertEqual(self.asks(self.dana, "openid age_18 verified_name")[1].status_code, 200)
        # A sign-in without any of it is as quiet as ever.
        self.assertEqual(self.asks(self.dana, "openid profile")[1].status_code, 302)

    def test_only_our_own_services_may_ask(self):
        with self.assertRaisesRegex(Exception, "our own services only"):
            self.service("stranger", "A stranger", trusted=False, scopes="openid age_18")
        with self.assertRaisesRegex(Exception, "our own services only"):
            self.service("stranger", "A stranger", trusted=False, scopes="openid verify")

    def test_off_nobody_is_told_and_nobody_is_asked(self):
        self.checked()
        with override_settings(VERIFY=False):
            said = self.answer(self.dana, "openid age_18")
            self.assertEqual((said["info"], said["tokens"]["scope"]), ({}, "openid"))
            self.assertNotIn("age_18", Client().get("/.well-known/openid-configuration").json()["scopes_supported"])

    def test_the_person_sees_who_was_told_and_takes_it_back(self):
        self.checked()
        self.answer(self.dana, "openid age_18 offline_access", tell=["age_18"])
        page = self.as_(self.dana).get("/verify/told/")
        self.assertContains(page, "UltraShop")
        self.assertContains(page, "Whether you are 18 or older")
        row = Disclosure.objects.get()
        self.assertEqual((row.scope, row.strength, row.ended_at), ("age_18", "met", None))
        self.do(self.person("eve@example.org", "Eve"), "/verify/told/", {"row": row.pk})
        self.assertIn("verified_claims", self.info())
        self.do(self.dana, "/verify/told/", {"row": row.pk})
        # From then on: the token it holds, the next one, and the next sign-in.
        self.assertEqual(self.info(), {})
        fresh = Client().post("/oauth/token", {"grant_type": "refresh_token", "refresh_token": self.refresh, "client_id": "ultrashop"}).json()
        self.assertNotIn("verified_claims", base64.urlsafe_b64decode(fresh["id_token"].split(".")[1] + "==").decode())
        self.assertEqual(self.asks(self.dana, "openid age_18")[1].status_code, 200)
        row.refresh_from_db()
        self.assertTrue(row.ended_by_person)
        self.assertContains(self.as_(self.dana).get("/verify/told/"), "Taken back on")

    def test_a_service_hears_nothing_any_more_when_the_proof_is_over(self):
        self.checked()
        self.answer(self.dana, "openid verified_name age_18")
        with self.committed():
            services.withdraw_identity(self.dana)
        self.assertEqual(self.info()["verified_claims"]["claims"], {"age_over_18": True})   # the age stays true
        self.assertEqual(list(Disclosure.objects.filter(ended_at__isnull=False).values_list("scope", "ended_by_person")), [("verified_name", False)])
        people.delete(self.dana, "age")
        self.assertEqual(self.info(), {})

    def test_a_yes_is_to_the_name_that_was_on_the_page(self):
        """Another name - after a deletion, or a marriage - is not told on the yes to the one before."""
        self.checked()
        self.answer(self.dana, "openid verified_name age_18")
        with self.committed():
            services.withdraw_identity(self.dana)
        self.checked(name="Dana Anders")
        self.assertEqual(self.info()["verified_claims"]["claims"], {"age_over_18": True})
        self.assertContains(self.asks(self.dana, "openid verified_name")[1], "Dana Anders")
        self.answer(self.dana, "openid verified_name age_18")
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        self.checked(name="Dana Anders")               # the same name: nothing to ask
        self.assertIn("name", json.dumps(self.info()))
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        self.checked(name="Dana Neu", before=services.SAME)
        self.assertEqual(self.info()["verified_claims"]["claims"], {"age_over_18": True})
        self.assertIsNotNone(Disclosure.objects.filter(scope="verified_name").order_by("-id").first().ended_at)

    def test_another_person_at_the_account_said_yes_to_nothing(self):
        self.checked()
        self.answer(self.dana, "openid verified_name age_18")
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        self.checked(name="Eve Fremd", before=services.OTHER)
        self.assertEqual(self.info(), {})
        self.assertFalse(Disclosure.objects.filter(ended_at__isnull=True).exists())
        self.assertEqual(Consent.objects.get().scope, "openid")

    def test_the_access_taken_back_altogether(self):
        self.checked()
        self.answer(self.dana, "openid age_18")
        provider.forget(self.dana, self.shop)
        self.assertIsNotNone(Disclosure.objects.get().ended_at)

    def test_who_was_told_is_forgotten_after_two_years(self):
        self.checked()
        self.answer(self.dana, "openid age_18")
        self.later(600)
        services.maintain()
        self.assertEqual(Disclosure.objects.count(), 1)
        self.later(740)
        services.maintain()
        self.assertEqual(Disclosure.objects.count(), 0)

    def test_statements_of_different_days_are_told_apart(self):
        self.checked()
        Proof.objects.filter(kind=Proof.AGE).update(at=timezone.now() - dt.timedelta(days=400), strength=Proof.PROVEN)
        found = self.answer(self.dana, "openid age_16 age_18 verified_name")["info"]["verified_claims"]
        self.assertEqual([(row["verification"]["assurance_level"], sorted(row["claims"])) for row in found],
                         [("proven", ["age_over_16", "age_over_18"]), ("met", ["family_name", "given_name", "name"])])

    def test_the_organisations_somebody_acts_for(self):
        organisation = self.confirmed()
        found = self.answer(self.dana, "openid organisations")["info"]["verified_claims"]["claims"]["organisations"]
        self.assertEqual([(row["id"], row["name"], row["country"]) for row in found], [(organisation.public_id, "Nordfertigung GmbH", "DE")])
        self.assertEqual(Disclosure.objects.get().about, [organisation.public_id])

    def test_a_missing_proof_leads_through_the_check_and_back(self):
        browser, page = self.asks(self.dana, "openid age_18")
        link = page.context["get_url"]
        self.assertTrue(link.startswith(STORE + "/verify/get/?for="))
        page = browser.get(link)
        self.assertContains(page, "What UltraShop asks for")
        self.assertNotContains(page, 'value="picture"')   # the service wants more than that
        self.assertContains(page, 'name="service" value="ultrashop"')
        self.do(self.dana, "/verify/identity/", {"way": "call", "service": "ultrashop"})
        case = Case.objects.get()
        self.assertContains(browser.get(f"/verify/case/{case.public_id}/"), "UltraShop")
        self.assertContains(browser.get(link), "Go on with the check")
        self.meet(case)
        page = browser.get(link)
        self.assertContains(page, "It can be confirmed")
        back = page.context["back"]
        self.assertTrue(back.startswith(STORE + "/oauth/authorize?"))
        self.assertContains(browser.get(back), "That you are 18 or older")
        # A way back nobody signed leads nowhere.
        self.assertRedirects(browser.get("/verify/get/?for=https://evil.example/"), "/verify/")
        # Somebody who is not that old is told so, and only they are.
        kim = self.person("kim@example.org", "Kim")
        self.checked(kim, birthday=born(17))
        browser, page = self.asks(kim, "openid age_18")
        self.assertContains(browser.get(page.context["get_url"]), "you are not that old yet")

    def test_no_consent_to_what_cannot_be_said(self):
        kim = self.person("kim@example.org", "Kim")
        self.checked(kim, birthday=born(17, 300))
        browser, page = self.asks(kim, "openid age_18")
        browser.post("/oauth/authorize/decide", {"request": page.context["key"], "decision": "allow", "tell": ["age_18", "verified_name"]})
        self.assertNotIn("age_18", Consent.objects.get(user=kim).scope)
        self.assertNotIn("verified_name", Consent.objects.get(user=kim).scope)


class MarkTests(PeopleCase):
    def named(self, name: str):
        self.dana.name = name
        self.dana.save()

    def test_changing_the_display_name_removes_the_mark_until_the_names_match_again(self):
        self.checked()
        self.named("Dana Beispiel")
        self.do(self.dana, "/verify/mark/", {"action": "show"})
        url = people.mark_of(self.dana.pk, self.dana.name)["url"]
        page = Client().get(url)
        self.assertContains(page, "Dana Beispiel")
        for secret in ("1980", "Maria", "dana@", "DE<"):
            self.assertNotContains(page, secret)

        def call(name):
            self.do(self.dana, "/account/", {"name": name})
            self.dana.refresh_from_db()
            self.assertEqual(self.dana.name, name)
            return people.mark_of(self.dana.pk, self.dana.name)
        self.assertIsNone(call("Dana B."))
        self.assertEqual(Client().get(url).status_code, 404)
        self.assertContains(self.as_(self.dana).get("/verify/"), "not shown until the names match again")
        self.assertIsNone(call("Ultra Support"))
        self.assertIsNotNone(call("Dana Beispiel"))
        self.assertIsNotNone(call("Dana Maria BEISPIEL"))   # the same name, written otherwise
        self.assertEqual(Client().get(url).status_code, 200)
        self.do(self.dana, "/verify/mark/", {"action": "hide"})
        self.assertEqual(Client().get(url).status_code, 404)

    def test_the_mark_under_an_older_review_goes_with_the_accounts_name(self):
        """A review keeps the name it was signed with."""
        self.checked()
        self.named("Dana Beispiel")
        people.show_mark(self.dana)
        before, otherwise = (self.dana.pk, "Dana Beispiel"), (self.dana.pk, "Dana Ultra")
        self.assertEqual(list(people.marks_of([before, otherwise])), [before])
        self.named("Dana Maria Beispiel")
        people.renamed(self.dana)
        self.assertEqual(list(people.marks_of([before, otherwise])), [before])      # the same person's name in another spelling
        self.named("Ultra Support")
        people.renamed(self.dana)
        self.assertEqual(people.marks_of([before, (self.dana.pk, "Ultra Support")]), {})

    def test_a_vowel_sign_makes_another_name(self):
        """In Latin letters an accent is left out; elsewhere the sign is the letter."""
        self.checked(name="मीना कुमार")
        for name, good in (("मीना कुमार", True), ("मोनू कुमारी", False), ("मना कमर", False)):
            self.named(name)
            people.show_mark(self.dana) if good else self.refused("is not the name we checked", people.show_mark, self.dana)
        self.assertNotEqual(names.plain("かき"), names.plain("がき"))
        self.assertEqual(names.plain("Ēṣa Ćwik Ёлкин"), names.plain("esa cwik елкин"))

    def test_whose_name_it_is(self):
        self.checked()
        for name, good in (("Dana Beispiel", True), ("Beispiel, Dana", True), ("Maria Beispiel", True), ("dana maria beispiel", True), ("Dana", False), ("Beispiel", False),
                           ("Dana Maria", False), ("Dana Beispiel GmbH", False), ("Dana Dana Beispiel", False), ("D. Beispiel", False), ("", False)):
            self.named(name)
            if good:
                people.show_mark(self.dana)
            else:
                self.refused("is not the name we checked", people.show_mark, self.dana)

    def test_no_child_has_a_mark(self):
        self.checked(birthday=born(17))
        self.named("Dana Beispiel")
        self.refused("18 or older", people.show_mark, self.dana)
        self.assertNotContains(self.as_(self.dana).get("/verify/"), 'id="mark"')


class PhoneTests(PeopleCase):
    def setUp(self):
        super().setUp()
        self.addCleanup(texts.outbox.clear)
        patch = mock.patch.object(texts, "can_send", return_value=True)
        patch.start()
        self.addCleanup(patch.stop)

    def code(self) -> str:
        return texts.outbox[-1][1].split()[0]

    def test_a_number_is_proven_and_not_kept(self):
        self.do(self.dana, "/verify/phone/", {"action": "send", "phone-number": "+49 170 / 123-4567"})
        self.assertContains(self.as_(self.dana).get("/verify/"), "ends in 67")
        self.assertContains(self.do(self.dana, "/verify/phone/", {"action": "confirm", "texted-code": "000000" if self.code() != "000000" else "111111"}), "not the code")
        self.do(self.dana, "/verify/phone/", {"action": "confirm", "texted-code": " ".join(self.code())})
        proof = people.phone_proof(self.dana.pk)
        self.assertEqual(proof.facts, {"ends": "67"})
        self.assertTrue(people.reached_at(self.dana.pk, "+491701234567"))
        self.assertFalse(people.reached_at(self.dana.pk, "+491701234568"))
        kept = json.dumps([list(Proof.objects.values_list("facts", "sealed", "person_hash")), list(PhoneCode.objects.values_list("number_hash", "ends", "code_hash")),
                           list(AuditEntry.objects.values_list("detail", flat=True))])
        self.assertNotIn("1234567", kept)
        # Used once.
        self.assertIsNone(people.confirm_phone(self.dana, self.code()))

    def test_five_tries_and_ten_minutes(self):
        people.send_phone_code(self.dana, "+491701234567")
        for _ in range(5):
            self.assertIsNone(people.confirm_phone(self.dana, "wrong"))
        self.assertIsNone(people.confirm_phone(self.dana, self.code()))
        people.send_phone_code(self.dana, "+491701234567")
        self.later(1)
        self.assertIsNone(people.confirm_phone(self.dana, self.code()))

    def test_few_texts_go_out(self):
        for number in ("0170 1234567", "+49", "+49170abc4567", "", "+4917012345678901"):
            self.refused("With the country", people.send_phone_code, self.dana, number)
        eve = self.person("eve@example.org", "Eve")
        for user in (self.dana, eve, self.dana):
            people.send_phone_code(user, "+491701234567")
        self.refused("to this number today", people.send_phone_code, eve, "+491701234567")
        with override_settings(AFFILIATE_TEXTS_PER_MONTH=2):
            self.refused("month's texts", people.send_phone_code, self.dana, "+491700000001")
        with override_settings(TEXTS_PER_DAY=3, TEXTS_ALERT_EMAIL="ops@example.org"):
            self.refused("Try again tomorrow", people.send_phone_code, eve, "+491700000002")
            self.refused("Try again tomorrow", people.send_phone_code, eve, "+491700000002")
        self.assertEqual(len([message for message in mail.outbox if "no more text messages" in message.subject]), 1)
        self.assertEqual(len(texts.outbox), 3)

    def test_one_that_did_not_go_out_is_not_counted(self):
        with mock.patch.object(texts, "send_text", side_effect=texts.TextError("The gateway is closed.")):
            self.refused("closed", people.send_phone_code, self.dana, "+491701234567")
        self.assertEqual(PhoneCode.objects.count(), 0)


class ShowTests(PeopleCase):
    def test_a_code_is_worth_the_weaker_of_the_two_checks_it_is_made_of(self):
        """The age from a call, the name from a picture."""
        self.checked(birthday=born(30))
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        self.checked(way=Case.PICTURE, birthday=born(30), name="Eve Fremd", before=services.SAME)
        self.assertEqual(services.age_proof(self.dana.pk).strength, Proof.MET)
        shown = show.check(show.make(self.dana, "age_18")["code"])
        self.assertEqual((shown.name, shown.strength), ("Eve F.", Proof.SEEN))

    def test_a_code_says_one_thing_and_who(self):
        self.checked()
        made = show.make(self.dana, "age_18")
        self.assertEqual((made["name"], made["text"]), ("Dana B.", "18 or older"))
        shown = show.check(made["code"])
        self.assertEqual((shown.what, shown.name, shown.strength, shown.organisation), ("age_18", "Dana B.", "met", ""))
        page = Client().get(urlsplit(made["url"]).path)
        self.assertContains(page, "18 or older")
        self.assertContains(page, "Dana B.")
        for secret in ("1980", "Maria", "Beispiel", "dana@"):
            self.assertNotContains(page, secret)
        page = self.do(self.dana, "/verify/show/", {"what": "age_18"})
        self.assertContains(page, "<svg")
        self.assertIn("no-store", page["Cache-Control"])
        self.assertContains(Client().get("/verify/check/", {"code": show.make(self.dana, "identity")["url"]}), "Their identity was checked")

    def test_a_code_is_refused_after_five_minutes_with_a_changed_byte_and_by_an_unknown_key(self):
        """Without a network: the check is made of the code and the key alone."""
        self.checked()
        code = show.make(self.dana, "age_18")["code"]
        at = show.check(code).at
        with mock.patch("socket.socket", side_effect=AssertionError("no network")), self.assertNumQueries(0):
            show.check(code, at + 300)
            self.refused("older than five minutes", show.check, code, at + 301)
            self.refused("from the future", show.check, code, at - 61)
            kid, payload, signature = code.split(".")
            said = base64.urlsafe_b64decode(payload + "=" * (-len(payload) % 4))
            for changed in (said.replace(b"Dana", b"Kira"), said.replace(b'"t":', b'"t": ')):
                self.refused("was changed", show.check, f"{kid}.{base64.urlsafe_b64encode(changed).decode().rstrip('=')}.{signature}")
            for place in range(0, len(signature), 9):
                other = signature[:place] + ("A" if signature[place] != "A" else "B") + signature[place + 1:]
                self.refused("was changed", show.check, f"{kid}.{payload}.{other}")
            letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
            spelling = letters[letters.index(signature[-1]) + 1]     # the same bytes, other bits left over
            self.refused("was changed", show.check, f"{kid}.{payload}.{signature[:-1]}{spelling}")
            stranger = Ed25519PrivateKey.generate()
            forged = f"{kid}.{payload}.{base64.urlsafe_b64encode(stranger.sign(show.CONTEXT + f'{kid}.{payload}'.encode())).decode().rstrip('=')}"
            self.refused("was changed", show.check, forged)
            self.refused("not signed by a key", show.check, f"deadbeef.{payload}.{signature}")
            for junk in ("", ".", "..", "a.b.c", "x" * 5000, f"{kid}.{payload}", f"{kid}.é.{signature}", f"{kid}.{payload}.{signature}.x"):
                with self.assertRaises(services.Refused):
                    show.check(junk)
        self.assertContains(Client().get(f"/verify/check/{kid}.{payload}.AAAA/"), "This code is not good")

    def test_the_keys_are_everybodys(self):
        found = Client().get("/v1/verify/keys")
        self.assertEqual((found.json()["seconds"], found["Access-Control-Allow-Origin"], len(found.json()["keys"])), (300, "*", 1))
        self.assertEqual(len(base64.urlsafe_b64decode(found.json()["keys"][0]["key"] + "=")), 32)
        with override_settings(VERIFY=False):
            self.assertEqual(Client().get("/v1/verify/keys").status_code, 404)

    def test_only_what_is_proven_can_be_shown(self):
        self.refused("no such proof", show.make, self.dana, "age_18")
        self.checked(birthday=born(17))
        self.assertEqual([row["what"] for row in show.choices(self.dana)], ["age_16", "identity"])
        self.refused("no such proof", show.make, self.dana, "age_18")
        self.refused("no such proof", show.make, self.dana, "acts", "xyz")

    def test_whoever_acts_for_an_organisation_shows_that(self):
        organisation = self.confirmed()
        made = show.make(self.dana, "acts", organisation.public_id)
        self.assertEqual(show.check(made["code"]).text, "May act for Nordfertigung GmbH")
        other = self.person("eve@example.org", "Eve")
        self.checked(other, name="Eve Muster")
        self.refused("no such proof", show.make, other, "acts", organisation.public_id)


class CallTests(PeopleCase):
    """The application's JSON calls."""

    def setUp(self):
        super().setUp()
        self.addCleanup(texts.outbox.clear)
        patch = mock.patch.object(texts, "can_send", return_value=True)
        patch.start()
        self.addCleanup(patch.stop)

    def bearer(self, user, scope: str = "openid verify") -> dict:
        grant = Grant.objects.create(user=user, client=Service.objects.get(client_id="ultraaccount"), scope=scope, auth_time=timezone.now())
        return {"Authorization": "Bearer " + provider.issue_tokens(grant)["access_token"]}

    def call(self, method: str, path: str, data=None, user=None, status: int = 200, **more) -> dict:
        with self.committed():
            answer = getattr(Client(), method)("/v1/verify/" + path, **({"data": data, "content_type": "application/json"} if data is not None else {}), headers=self.bearer(user or self.dana, **more))
        self.assertEqual(answer.status_code, status, answer.content[:400])
        return answer.json()

    def test_who_may_call(self):
        self.assertIn("verify", Service.objects.get(client_id="ultraaccount").allowed_scopes())
        self.assertEqual(Client().get("/v1/verify/me").status_code, 401)
        self.assertEqual(self.call("get", "me", scope="openid profile", status=403)["error"], "insufficient_scope")
        with override_settings(VERIFY=False):
            self.call("get", "me", status=404)
        found = self.call("get", "me")
        self.assertEqual((found["proofs"], found["cases"], found["show"], found["mark"]["possible"]), ([], [], [], False))

    def test_a_check_by_a_picture(self):
        case = self.call("post", "cases", {"kind": "identity", "way": "picture"})
        self.assertEqual((list(case["for_you"]), case["way"]), (["picture"], "picture"))
        with self.committed():
            sent = Client().post(f"/v1/verify/cases/{case['id']}/evidence", picture(), content_type="image/jpeg", headers=self.bearer(self.dana))
        self.assertEqual((sent.status_code, len(sent.json()["papers"]), list(sent.json()["for_us"])), (200, 1, ["picture"]))
        self.assertEqual(self.call("delete", f"cases/{case['id']}/evidence")["papers"], [])
        self.assertEqual(self.files(), [])
        answer = Client().post(f"/v1/verify/cases/{case['id']}/evidence", b"x" * (10 * 1024 * 1024 + 2), content_type="image/jpeg", headers=self.bearer(self.dana))
        self.assertEqual(answer.status_code, 413)
        answer = Client().post(f"/v1/verify/cases/{case['id']}/evidence", b"no picture", content_type="image/jpeg", headers=self.bearer(self.dana))
        self.assertEqual((answer.status_code, answer.json()["error"]), (409, "refused"))
        with self.committed():
            Client().post(f"/v1/verify/cases/{case['id']}/evidence", picture(), content_type="image/jpeg", headers=self.bearer(self.dana))
        self.looked(Case.objects.get())
        found = self.call("get", "me")
        self.assertEqual({row["kind"]: row["strength"] for row in found["proofs"]}, {"identity": "seen", "age": "seen"})
        self.assertEqual(found["proofs"][1]["over"], 18)
        self.assertNotIn("1980", json.dumps(found))
        eve = self.person("eve@example.org", "Eve")
        self.call("get", f"cases/{case['id']}", user=eve, status=404)

    def test_an_organisation_from_the_application_to_its_people(self):
        wrong = self.call("post", "cases", {"kind": "company", "name": "Nordfertigung GmbH", "country": "Germany"}, status=400)
        self.assertIn("country", wrong["fields"])
        case = self.call("post", "cases", {"kind": "company", "name": "Nordfertigung GmbH", "country": "DE", "register": "Amtsgericht Bochum", "number": "HRB 12345", "how": "register"})
        row = Case.objects.get()
        services.record_entry(row, self.vera, **ENTRY)
        code = self.letter(row)
        self.call("post", f"cases/{case['id']}/code", {"code": "WRONG"}, status=409)
        self.assertEqual(row.letters.get().tries, 1)   # the refusal keeps the count
        self.assertEqual(self.call("post", f"cases/{case['id']}/code", {"code": code})["said"], "The code is right: the address is proven.")
        self.assertEqual(self.call("post", f"cases/{case['id']}/call", {"wish": "Monday"})["call"]["state"], "asked")
        self.call("post", f"cases/{case['id']}/held", {}, status=404)
        self.meet(row)
        services.decide_acting(row, self.vera, "register", "Named there.")
        with self.committed():
            services.confirm(row, self.vera)
        found = self.call("get", "me")
        organisation = found["organisations"][0]["id"]
        managed = self.call("get", f"organisation/{organisation}")
        self.assertEqual((managed["confirmed"], managed["may_manage"], [person["me"] for person in managed["people"]]), (True, True, [True]))
        managed = self.call("post", f"organisation/{organisation}/invite", {"email": "eve@example.org"})
        self.assertEqual(managed["invitations"][0]["email"], "eve@example.org")
        managed = self.call("post", f"organisation/{organisation}/uninvite", {"invitation": managed["invitations"][0]["id"]})
        self.assertEqual(managed["invitations"], [])
        self.assertEqual(self.call("post", f"organisation/{organisation}/domain", {"domain": "nordfertigung.example"})["domain"], "nordfertigung.example")
        self.call("get", f"organisation/{organisation}", user=self.person("eve@example.org", "Eve"), status=404)
        self.assertEqual(self.call("post", "show", {"what": "acts", "organisation": organisation})["text"], "May act for Nordfertigung GmbH")
        self.assertEqual(self.call("post", f"organisation/{organisation}/leave", {})["acting"], False)

    def test_phone_mark_and_taking_back(self):
        found = self.call("post", "phone", {"number": "+491701234567"})
        self.assertEqual(found["texted"]["ends"], "67")
        self.call("post", "phone/code", {"code": "wrong"}, status=400)
        self.assertEqual(PhoneCode.objects.get().tries, 1)
        code = PhoneTests.code(self)
        self.assertEqual([row["kind"] for row in self.call("post", "phone/code", {"code": code})["proofs"]], ["phone"])
        self.call("put", "mark", {}, status=409)
        self.checked()
        self.dana.name = "Dana Beispiel"
        self.dana.save()
        self.assertTrue(self.call("put", "mark", {})["mark"]["shown"])
        self.assertFalse(self.call("delete", "mark")["mark"]["asked"])
        self.assertEqual([row["kind"] for row in self.call("delete", "proofs/phone")["proofs"]], ["identity", "age"])
        self.assertEqual(self.call("delete", "proofs/age")["proofs"], [])
        self.call("delete", "proofs/none", status=409)
        self.call("delete", "told/1", status=409)


class ErasedTests(PeopleCase):
    def test_an_erased_account_leaves_nothing_behind(self):
        self.addCleanup(texts.outbox.clear)
        self.checked()
        self.dana.name = "Dana Beispiel"
        self.dana.save()
        people.show_mark(self.dana)
        with mock.patch.object(texts, "can_send", return_value=True):
            people.send_phone_code(self.dana, "+491701234567")
            people.confirm_phone(self.dana, PhoneTests.code(self))
        shop = Service.objects.create(client_id="ultrashop", name="UltraShop", redirect_uris=CALLBACK, trusted=True, scopes="openid age_18")
        Consent.objects.create(user=self.dana, client=shop, scope="openid age_18")
        self.assertIn("verified_claims", told.verified_claims(self.dana, shop, ["age_18"]))
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() + dt.timedelta(days=3))
        with self.committed():
            services.ask_for_call(services.ask_for_identity(self.dana), self.dana, "Tomorrow")
        self.assertEqual(Disclosure.objects.count() + Mark.objects.count() + PhoneCode.objects.count(), 3)
        with self.committed():
            closure.erase(self.dana)
        for table in (Proof, Mark, PhoneCode, Disclosure, Evidence, Case, Call):
            self.assertFalse(table.objects.exists(), table)

    def test_nor_does_one_that_sent_a_picture(self):
        with self.committed():
            services.send_picture(services.ask_for_identity(self.dana, Case.PICTURE), self.dana, SimpleUploadedFile("id.jpg", picture()))
        with self.committed():
            closure.erase(self.dana)
        self.assertEqual((self.files(), Evidence.objects.count(), Case.objects.count()), ([], 0, 0))


class ConstantTests(PeopleCase):
    def test_the_ages_and_the_scopes_fit(self):
        self.assertTrue(set(told.AGE_SCOPES.values()) <= set(constants.AGES))
        self.assertEqual(constants.SHOW_SECONDS, 300)
