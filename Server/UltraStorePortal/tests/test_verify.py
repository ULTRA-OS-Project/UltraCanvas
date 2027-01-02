"""UltraVerify, phase 1 (verify/): organisations and the people who act for
them, through the pages and the services - and what must never happen
(Docs/Research/UltraVerifyDesignProposal.md, 10).

VIES and the websites are stand-ins here: nothing in a test goes out."""

from __future__ import annotations

import datetime as dt
import io
import json
import re
import shutil
import socket
import ssl
import tempfile
import threading
import time
from contextlib import contextmanager, nullcontext, suppress
from pathlib import Path
from unittest import mock

from cryptography import x509
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, NoEncryption, PrivateFormat
from cryptography.x509.oid import NameOID
from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.core.files.uploadedfile import SimpleUploadedFile
from django.core.management import call_command
from django.db import connections
from django.test import Client, TestCase, TransactionTestCase, override_settings, skipUnlessDBFeature
from django.utils import timezone

from ultrastore_portal import waiting
from ultrastore_portal.accounts import closure, two_factor
from ultrastore_portal.accounts.models import TwoFactor
from ultrastore_portal.accounts.roles import allowed
from ultrastore_portal.store import services as store
from ultrastore_portal.store import verification
from ultrastore_portal.store.models import AuditEntry, Publisher, Setting, TermsVersion
from ultrastore_portal.verify import letter_text, names, seal, services
from ultrastore_portal.verify.db import alias
from ultrastore_portal.verify.methods import domain, vies
from ultrastore_portal.verify.methods.person import turns
from ultrastore_portal.verify.models import Call, Case, Evidence, Invitation, Letter, Message, Organisation, Proof, Representative

User = get_user_model()
PASSWORD = "a long enough password"
STORE, ACCOUNT, VERIFY = "https://store.ultraos.eu", "https://account.ultraos.eu", "https://verify.ultraos.eu"
KEY = "5a" * 32
ADDRESS = "Nordfertigung GmbH\nWerkstrasse 4\n44789 Bochum\nGermany"
ENTRY = {"register": "Amtsgericht Bochum", "number": "HRB 12345", "name": "Nordfertigung GmbH", "address": ADDRESS, "said": "Managing director: Dana Beispiel"}
PDF = b"%PDF-1.4 the authority of Dana Beispiel"
ASK_VIES = vies.ask   # the real one: every test has a stand-in in its place
CODE = re.compile(r'<p class="code">([^<]+)</p>')


def vies_says(**said):
    return mock.patch.object(vies, "ask", return_value=said or None)


@contextmanager
def web_server(folder: Path, says):
    """A website on this machine: it reads what is asked, and `says` answers.
    Its port, and what a browser that trusts it would use."""
    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "localhost")])
    now = dt.datetime.now(dt.timezone.utc)
    certificate = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key()).serial_number(1)
                   .not_valid_before(now - dt.timedelta(days=1)).not_valid_after(now + dt.timedelta(days=1))
                   .add_extension(x509.SubjectAlternativeName([x509.DNSName("localhost")]), False)
                   .add_extension(x509.BasicConstraints(ca=True, path_length=0), True).sign(key, hashes.SHA256()))
    pem = folder / "site.pem"
    pem.write_bytes(key.private_bytes(Encoding.PEM, PrivateFormat.PKCS8, NoEncryption()) + certificate.public_bytes(Encoding.PEM))
    ours = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ours.load_cert_chain(pem)
    listening = socket.create_server(("127.0.0.1", 0))

    def serve():
        while True:
            try:
                plain, _ = listening.accept()
            except OSError:   # the test is over
                return
            try:
                with ours.wrap_socket(plain, server_side=True) as connection:
                    connection.recv(4096)

                    def send(data: bytes) -> None:
                        connection.sendall(data)
                        time.sleep(0.05)
                    says(send)
            except OSError:   # it hung up
                pass

    threading.Thread(target=serve, daemon=True).start()
    try:
        yield listening.getsockname()[1], ssl.create_default_context(cafile=pem)
    finally:
        with suppress(OSError):
            listening.shutdown(socket.SHUT_RDWR)
        listening.close()


class Helpers:
    databases = "__all__"

    @classmethod
    def people(cls):
        cls.admin = User.objects.create_superuser("admin@example.org", PASSWORD, name="Alex")
        cls.vera = cls.operator("vera@example.org", "Vera")
        cls.viktor = cls.operator("viktor@example.org", "Viktor")
        cls.dana = cls.person("dana@example.org", "Dana")
        TermsVersion.objects.create(version=1, text="Be good.")

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ultraverify-test-"))
        self.addCleanup(shutil.rmtree, self.folder, True)
        override = override_settings(
            BASE_URL=STORE, ACCOUNT_URL="", VERIFY=True, VERIFY_URL="", VERIFY_KEY=KEY, VERIFY_DIR=self.folder / "verify", VERIFY_PUBLISHER_MONTHS=6,
            PUBLISH_DIR=self.folder / "public", MEDIA_ROOT=self.folder / "media", SIGNING_SEED="", PROMOTE=False, AFFILIATES=False,
            SELLER_NAME="ULTRA OS Development GmbH", SELLER_ADDRESS="Teststrasse 1\n10115 Berlin", SELLER_VAT_ID="")
        override.enable()
        self.addCleanup(override.disable)
        cache.clear()
        # Whatever a test does not say itself gets no answer.
        for target, name in ((vies, "ask"), (domain, "fetch")):
            patch = mock.patch.object(target, name, side_effect=domain.NotReached("not in a test") if name == "fetch" else None, return_value=None)
            patch.start()
            self.addCleanup(patch.stop)

    # -- helpers ---------------------------------------------------------
    @contextmanager
    def committed(self):
        """What waits for the commit runs: the mails, and the files of papers
        that are gone - in both databases, when UltraVerify has its own."""
        with self.captureOnCommitCallbacks(execute=True):
            if alias() == "default":
                yield
            else:
                with self.captureOnCommitCallbacks(using=alias(), execute=True):
                    yield

    @staticmethod
    def person(email: str, name: str):
        return User.objects.create_user(email, PASSWORD, name=name, email_verified=True)

    @staticmethod
    def operator(email: str, name: str, role: str = "verifier", factor: bool = True):
        user = User.objects.create_user(email, PASSWORD, name=name, email_verified=True, is_staff=True, operator_roles=[role])
        if factor:
            TwoFactor.objects.create(user=user, secret="JBSWY3DPEHPK3PXP", enabled_at=timezone.now())
        return user

    def as_(self, user) -> Client:
        client = Client()
        client.force_login(user)
        return client

    def do(self, user, url: str, data: dict | None = None, **kwargs):
        with self.committed():
            return self.as_(user).post(url, data or {}, **kwargs)

    def ask(self, user=None, **more) -> Case:
        given = {"kind": "company", "name": "Nordfertigung GmbH", "country": "DE", "register": "Amtsgericht Bochum", "number": "HRB 12345", "how": "register"}
        with self.committed():
            return services.ask_for_organisation(user or self.dana, **{**given, **more})

    def meet(self, case: Case, operator=None, name: str = "Dana Beispiel", birthday=dt.date(1980, 5, 17), expires=None, before: str = "") -> Proof:
        """The video call, from the wish to what was written down - for
        somebody who was not met before."""
        applicant = User.objects.get(pk=case.account)
        if not [question for question in services.questions(case) if question.key in ("acts", "identity") and "call" in question.missing]:
            return services.identity_of(case.account)
        with self.committed():
            services.ask_for_call(case, applicant, "Tomorrow at ten")
            services.set_call(case, operator or self.vera, timezone.now() + dt.timedelta(days=1), "https://call.example/room")
            first, _, surname = name.rpartition(" ")
            return services.record_call(case, operator or self.vera, first=first, surname=surname, birthday=birthday, document="passport", country="DE", before=before,
                                        expires=expires or timezone.localdate() + dt.timedelta(days=2000))

    def letter(self, case: Case, operator=None) -> str:
        with self.committed():
            return services.make_letter(case, operator or self.vera)[1]

    def ready(self, user=None, *, entry: dict | None = None, **more) -> Case:
        """A case in which the three questions are answered."""
        user = user or self.dana
        case = self.ask(user, **more)
        services.record_entry(case, self.vera, **{**ENTRY, **(entry or {})})
        services.enter_code(case, user, self.letter(case))
        self.meet(case)
        services.decide_acting(case, self.vera, "self" if more.get("kind") == "trader" else "register" if more.get("how", "register") == "register" else "authority",
                               "The entry names them.")
        case.refresh_from_db()
        return case

    def confirmed(self, user=None, **more) -> Organisation:
        case = self.ready(user, **more)
        with self.committed():
            services.confirm(case, self.vera)
        return Organisation.objects.get(pk=case.organisation_id)

    def refused(self, text: str, call, *args, **kwargs):
        with self.assertRaises(services.Refused) as raised:
            call(*args, **kwargs)
        self.assertIn(text, str(raised.exception))

    def state(self, case: Case) -> str:
        case.refresh_from_db()
        return case.state

    def later(self, days: int):
        """So many days after the test began."""
        self.began = getattr(self, "began", None) or timezone.now()
        patch = mock.patch.object(timezone, "now", return_value=self.began + dt.timedelta(days=days))
        patch.start()
        self.addCleanup(patch.stop)
        return patch

    def renewal(self, organisation: Organisation, why: str = "Look again.") -> Case:
        """The confirmation put before a verifier again."""
        services._look_again(organisation, why)
        return organisation.cases.get(purpose=Case.RENEWAL, state__in=Case.OPEN)

    def helper(self, organisation: Organisation, email: str = "eve@example.org", name: str = "Eve"):
        """Somebody Dana invited, whose identity was checked: they act for it as well."""
        user = self.person(email, name)
        with self.committed():
            case = services.join(services.invite(organisation, self.dana, email), user)
        self.meet(case, name=f"{name} Muster")
        self.assertTrue(services.is_representative(user.pk, organisation))
        return user


class VerifyCase(Helpers, TestCase):
    @classmethod
    def setUpTestData(cls):
        cls.people()


class LetterTests(VerifyCase):
    """The letter goes where the record says, and its code is good once."""

    def test_the_letter_goes_to_the_address_in_the_record_and_to_no_other(self):
        page = self.as_(self.dana).get("/verify/new/")
        self.assertNotIn("address", [name.lower() for name in page.context["form"].fields])
        answer = self.do(self.dana, "/verify/new/", {
            "kind": "company", "name": "Nordfertigung GmbH", "country": "DE", "register": "Amtsgericht Bochum", "number": "HRB 12345", "how": "register",
            "address": "A stranger, Elsewhere 1", "letter_address": "A stranger, Elsewhere 1"})
        case = Case.objects.get()
        self.assertRedirects(answer, f"/verify/case/{case.public_id}/")
        self.assertNotIn("stranger", json.dumps(case.said))
        # No letter before the record is there.
        self.do(self.vera, f"/operator/verify/{case.public_id}/letter/")
        self.assertEqual(Letter.objects.count(), 0)
        with self.committed():
            services.record_entry(case, self.vera, **ENTRY)
        page = self.do(self.vera, f"/operator/verify/{case.public_id}/letter/", {"address": "A stranger, Elsewhere 1"})
        self.assertContains(page, "Werkstrasse 4")
        self.assertNotContains(page, "stranger")
        self.assertEqual(Letter.objects.get().address, ADDRESS)
        self.assertEqual(page["Cache-Control"].count("no-store"), 1)
        # The organisation's name stands over the address, once.
        printed = page.context["letter"].address
        self.assertEqual(printed.count("Nordfertigung GmbH"), 1)
        self.assertEqual(printed.partition("\n")[0], "Nordfertigung GmbH")
        self.assertEqual(letter_text._to("Nord GmbH", "Werkstr. 4\n44787 Bochum"), "Nord GmbH\nWerkstr. 4\n44787 Bochum")
        self.assertEqual(letter_text._to("Nord GmbH", "NORD GMBH\nWerkstr. 4"), "NORD GMBH\nWerkstr. 4")

    def test_a_code_works_once_and_for_its_case_alone(self):
        case, other = self.ask(), self.ask(name="Suedfertigung GmbH", number="HRB 9")
        services.record_entry(case, self.vera, **ENTRY)
        services.record_entry(other, self.vera, **{**ENTRY, "number": "HRB 9", "name": "Suedfertigung GmbH"})
        code, second = self.letter(case), self.letter(other)
        self.refused("not the code", services.enter_code, other, self.dana, code)
        self.assertIsNone(other.organisation.proof(Proof.ADDRESS))
        eve = self.person("eve@example.org", "Eve")
        self.refused("not your case", services.enter_code, case, eve, code)
        services.enter_code(case, self.dana, " " + code.lower().replace("-", " ") + " ")
        self.assertIsNotNone(case.organisation.proof(Proof.ADDRESS))
        self.refused("No letter", services.enter_code, case, self.dana, code)
        services.enter_code(other, self.dana, second)

    def test_five_wrong_tries_and_the_code_is_dead(self):
        case = self.ask()
        services.record_entry(case, self.vera, **ENTRY)
        code = self.letter(case)
        for left in ("4 more tries", "3 more tries", "2 more tries", "1 more try", "last try"):
            page = self.do(self.dana, f"/verify/case/{case.public_id}/", {"action": "code", "code-code": "WRONG"})
            self.assertContains(page, left)
        self.refused("No letter", services.enter_code, case, self.dana, code)
        self.assertIsNone(case.organisation.proof(Proof.ADDRESS))
        # The applicant asks for another one, and an operator prints it.
        case.refresh_from_db()
        self.assertEqual((services.todo(case).applicant.get("letter"), "letter" in services.todo(case).operator), ("Ask for another letter", False))
        services.ask_for_letter(case, self.dana)
        case.refresh_from_db()
        self.assertIn("letter", services.todo(case).operator)
        services.enter_code(case, self.dana, self.letter(case))

    def test_a_code_is_good_for_sixty_days(self):
        case = self.ask()
        services.record_entry(case, self.vera, **ENTRY)
        code = self.letter(case)
        self.assertEqual((Letter.objects.get().expires - Letter.objects.get().created).days, 60)
        with mock.patch.object(timezone, "now", return_value=timezone.now() + dt.timedelta(days=61)):
            self.refused("No letter", services.enter_code, case, self.dana, code)

    def test_printing_again_ends_the_code_before_and_the_code_is_kept_nowhere(self):
        case = self.ask()
        services.record_entry(case, self.vera, **ENTRY)
        first, second = self.letter(case), self.letter(case)
        self.assertNotEqual(first, second)
        self.refused("not the code", services.enter_code, case, self.dana, first)
        services.enter_code(case, self.dana, second)
        plain = second.replace("-", "").lower()
        with connections[alias()].cursor() as cursor:
            cursor.execute("SELECT code_hash, address FROM verify_letter")
            self.assertFalse([row for row in cursor.fetchall() if plain in "".join(row).lower()])
        self.assertNotIn(plain, json.dumps(list(AuditEntry.objects.values_list("detail", flat=True))).lower())

    def test_another_address_in_the_record_ends_the_letter_and_the_proof(self):
        case = self.ask()
        services.record_entry(case, self.vera, **ENTRY)
        old = self.letter(case)
        services.record_entry(case, self.vera, **{**ENTRY, "address": "Nordfertigung GmbH\nNeue Strasse 9\n44789 Bochum"})
        self.refused("No letter", services.enter_code, case, self.dana, old)
        services.enter_code(case, self.dana, self.letter(case))
        self.assertIsNotNone(case.organisation.proof(Proof.ADDRESS))
        services.record_entry(case, self.vera, **ENTRY)
        self.assertIsNone(case.organisation.proof(Proof.ADDRESS))
        # Written down again with the same address, the letter stays good.
        code = self.letter(case)
        services.record_entry(case, self.vera, **{**ENTRY, "said": "Two managing directors"})
        services.enter_code(case, self.dana, code)


class DecisionTests(VerifyCase):
    """Three questions, a person who decides, and two of them where it says so."""

    def test_nobody_confirms_while_a_question_is_open(self):
        case = self.ask()
        self.refused("Does it exist?", services.confirm, case, self.vera)
        services.record_entry(case, self.vera, **ENTRY)
        self.refused("Is it really them?", services.confirm, case, self.vera)
        services.enter_code(case, self.dana, self.letter(case))
        self.refused("May this person act for it?", services.confirm, case, self.vera)
        self.meet(case)
        self.refused("May this person act for it?", services.confirm, case, self.vera)
        services.decide_acting(case, self.vera, "register", "Line 4 names her.")
        for wrong in (self.admin, self.dana, self.operator("rob@example.org", "Rob", "reviewer")):
            self.refused("Only a verifier", services.confirm, case, wrong)
        self.assertIsNone(case.organisation.confirmed)
        self.assertEqual(self.as_(self.dana).get(f"/verify/o/{case.organisation.public_id}/").status_code, 404)
        self.assertEqual(services.confirm(case, self.vera).state, Case.CONFIRMED)
        self.assertIsNotNone(case.organisation.confirmed)

    def test_through_the_pages_from_the_application_to_the_mark(self):
        with vies_says(valid=True, name="NORDFERTIGUNG  GMBH", requestIdentifier="WAPI123"):
            self.do(self.dana, "/verify/new/", {"kind": "company", "name": "Nordfertigung", "country": "de", "register": "Bochum", "number": "HRB 12345", "vat_id": "de 123 456 789",
                                                "domain": "https://www.Nordfertigung.example/start", "position": "Managing director", "how": "authority"})
        case = Case.objects.get()
        self.assertEqual((case.organisation.domain, case.organisation.vat_id, case.organisation.country), ("nordfertigung.example", "DE123456789", "DE"))
        theirs, ours = f"/verify/case/{case.public_id}/", f"/operator/verify/{case.public_id}/"
        self.assertContains(self.as_(self.vera).get("/operator/verify/"), "Look up the register entry")
        self.assertContains(self.as_(self.vera).get("/operator/"), 'badge ms-auto bg-warning-subtle text-warning-emphasis">1<')
        self.do(self.vera, ours, {"action": "record", **{"record-" + key: value for key, value in ENTRY.items()}})
        code = CODE.search(self.do(self.vera, ours + "letter/").content.decode()).group(1)
        self.assertIn("a letter is on its way", mail.outbox[-1].subject)
        self.assertEqual(self.state(case), Case.APPLICANT)
        self.do(self.dana, theirs, {"action": "code", "code-code": code})
        self.do(self.dana, theirs, {"action": "paper", "paper-file": SimpleUploadedFile("authority.pdf", PDF)})
        self.do(self.dana, theirs, {"action": "call", "call-wish": "Monday at ten"})
        at = (timezone.now() + dt.timedelta(days=2)).strftime("%Y-%m-%dT%H:%M")
        self.do(self.vera, ours, {"action": "set_call", "set_call-at": at, "set_call-link": "https://call.example/room-7"})
        self.assertIn("https://call.example/room-7", mail.outbox[-1].body)
        self.assertContains(self.as_(self.dana).get(theirs), "https://call.example/room-7")
        held = {"action": "held", "held-first": "Dana", "held-surname": "Beispiel", "held-birthday": "1980-05-17", "held-document": "passport", "held-country": "DE", "held-expires": "2031-01-31"}
        self.assertContains(self.do(self.vera, ours, held), "This field is required")   # nobody ticked that both were seen
        self.assertFalse(Proof.objects.filter(kind=Proof.IDENTITY).exists())
        self.do(self.vera, ours, {**held, "held-seen": "on"})
        paper = Evidence.objects.get()
        opened = self.do(self.vera, f"{ours}paper/{paper.pk}/")
        self.assertEqual((opened.content, opened["Content-Type"]), (PDF, "application/pdf"))
        self.assertIn("sandbox", opened["Content-Security-Policy"])
        self.assertContains(self.as_(self.vera).get(ours), '<option value="authority" selected>')   # what the applicant said is what the form begins with
        self.do(self.vera, ours, {"action": "acts", "acts-basis": "authority", "acts-note": "Authority of 3 March, signed by the managing director."})
        self.assertFalse(Evidence.objects.exists())
        self.assertEqual(list((self.folder / "verify").iterdir()), [])
        self.assertContains(self.as_(self.vera).get(ours), 'name="action" value="confirm"')
        self.do(self.vera, ours, {"action": "confirm"})
        organisation = Organisation.objects.get()
        self.assertIsNotNone(organisation.confirmed)
        page = Client().get(f"/verify/o/{organisation.public_id}/")
        for text in ("Confirmed company", "Nordfertigung GmbH", "Amtsgericht Bochum", "HRB 12345", "Its VAT id is valid"):
            self.assertContains(page, text)
        for text in ("Werkstrasse", "Dana", "Beispiel", "dana@example.org"):
            self.assertNotContains(page, text)
        self.assertEqual(self.as_(self.dana).get("/verify/").context["acting"][0].organisation, organisation)

    def test_a_university_and_an_authority_need_two_different_operators(self):
        for number, kind in enumerate(("university", "authority")):
            entry = {"name": f"Beispiel {kind}", "number": f"NR {number}"}
            case = self.ready(kind=kind, name=entry["name"], how="authority", entry=entry)
            case = services.confirm(case, self.vera)
            self.assertEqual((case.state, case.organisation.confirmed), (Case.OPERATOR, None))
            self.refused("you are the first", services.confirm, case, self.vera)
            self.assertIsNone(case.organisation.confirmed)
            page = self.do(self.vera, f"/operator/verify/{case.public_id}/", {"action": "confirm"}, follow=True)
            self.assertContains(page, "you are the first")
            self.refused("Only a verifier", services.confirm, case, self.admin)
            self.assertEqual(services.confirm(case, self.viktor).state, Case.CONFIRMED)
            self.assertEqual(case.organisation.confirmed.facts["operators"], [self.vera.pk, self.viktor.pk])

    def test_a_record_written_down_again_takes_the_first_agreement_back(self):
        case = self.ready(kind="university", how="authority")
        services.confirm(case, self.vera)
        services.record_entry(case, self.viktor, **{**ENTRY, "said": "Something else"})
        case.refresh_from_db()
        self.assertIsNone(case.first_by)
        self.assertEqual(services.confirm(case, self.viktor).state, Case.OPERATOR)

    def test_a_refusal_takes_the_first_agreement_back(self):
        case = self.ready(kind="university", how="authority")
        services.confirm(case, self.vera)
        services.refuse(case, self.vera, "The authority is forged.")
        services.reply(case, self.dana, "It is not.")
        services.resume(case, self.viktor)
        self.assertEqual(services.confirm(case, self.viktor).state, Case.OPERATOR)
        self.assertIsNone(case.organisation.confirmed)

    def test_who_may_act_is_decided_anew_for_another_entry(self):
        case = self.ready(kind="trader", name="Dana Beispiel", entry={"name": "Dana Beispiel"})
        self.assertEqual(services.open_questions(case), [])
        # Read again, and written a little differently: nothing changed.
        services.record_entry(case, self.vera, **{**ENTRY, "name": "DANA  BEISPIEL", "number": "HRB-12345"})
        self.assertEqual(services.open_questions(case), [])
        for change in ({"name": "Max Anders"}, {"name": "Max Anders", "number": "HRB 9"}):
            services.record_entry(case, self.vera, **{**ENTRY, **change})
            self.refused("May this person act for it?", services.confirm, case, self.vera)
            services.decide_acting(case, self.vera, "self", "The same name.")

    def test_the_other_kinds_need_one(self):
        for number, kind in enumerate(("company", "trader", "association", "school")):
            case = self.ready(kind=kind, entry={"number": f"NR {number}"})
            self.assertEqual(services.confirm(case, self.vera).state, Case.CONFIRMED, kind)

    def test_a_trader_acts_by_being_the_person(self):
        case = self.ask(kind="trader")
        services.record_entry(case, self.vera, **ENTRY)
        self.refused("both come first", services.decide_acting, case, self.vera, "self", "It is her.")
        self.refused("Say what shows", services.decide_acting, case, self.vera, "register", "It is her.")
        self.meet(case)
        services.decide_acting(case, self.vera, "self", "The same name.")

    def test_nobody_decides_on_their_own(self):
        case = self.ask(self.vera)
        self.refused("This is your own", services.record_entry, case, self.vera, **ENTRY)
        services.record_entry(case, self.viktor, **ENTRY)
        organisation = self.confirmed(self.viktor, name="Viktor GmbH", entry={"name": "Viktor GmbH", "number": "HRB 77"})
        self.refused("This is your own", services.withdraw, organisation, self.viktor, "No.")

    def test_a_refusal_is_answered_once_and_somebody_else_decides(self):
        case = self.ask()
        ours, theirs = f"/operator/verify/{case.public_id}/", f"/verify/case/{case.public_id}/"
        self.assertContains(self.do(self.vera, ours, {"action": "refuse", "refuse-text": ""}), "This field is required")
        self.do(self.vera, ours, {"action": "refuse", "refuse-text": "The register has no such entry."})
        self.assertEqual(self.state(case), Case.REFUSED)
        self.assertIn("The register has no such entry.", mail.outbox[-1].body)
        self.do(self.dana, theirs, {"action": "reply", "reply-text": "It moved to Dortmund."})
        self.assertEqual(self.state(case), Case.OPERATOR)
        self.assertContains(self.as_(self.viktor).get("/operator/verify/"), "Decide on the reply")
        # Nothing else happens in it until then, and whoever refused decides nothing.
        self.refused("Decide on that first", services.record_entry, case, self.viktor, **ENTRY)
        self.refused("A second verifier", services.resume, case, self.vera, "")
        self.refused("A second verifier", services.refuse, case, self.vera, "Still no.")
        services.resume(case, self.viktor, "You are right.")
        services.record_entry(case, self.vera, **ENTRY)
        services.refuse(case, self.vera, "It is dissolved.")
        self.refused("no refusal", services.reply, case, self.dana, "Again.")
        self.assertNotContains(self.as_(self.dana).get(theirs), 'value="reply"')

    def test_a_question_waits_for_its_answer(self):
        case = self.ask()
        self.do(self.vera, f"/operator/verify/{case.public_id}/", {"action": "ask", "ask-text": "Which of the two entries is it?"})
        self.assertEqual(self.state(case), Case.APPLICANT)
        self.assertIn("Which of the two", mail.outbox[-1].body)
        self.assertEqual(services.waiting_count(), 0)
        self.do(self.dana, f"/verify/case/{case.public_id}/", {"action": "answer", "answer-text": "The second."})
        self.assertEqual(self.state(case), Case.OPERATOR)
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "The second.")

    def test_the_same_entry_is_confirmed_once_and_a_look_alike_is_shown(self):
        first = self.confirmed()
        eve = self.person("eve@example.org", "Eve")
        case = self.ready(eve)
        self.refused("confirmed already", services.confirm, case, self.vera)
        alike = self.ask(eve, name="Nordfertigunq GmbH", number="HRB 1")
        self.assertEqual([(row.pk, why) for row, why in services.similar(alike.organisation)], [(first.pk, "a name that looks like it")])
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{alike.public_id}/"), "a name that looks like it")
        far = self.ask(eve, name="Suedholz AG", number="HRB 2")
        self.assertEqual(services.similar(far.organisation), [])

    def test_a_confirmation_is_taken_back_with_a_reason(self):
        organisation = self.confirmed()
        url = f"/operator/verify/organisations/{organisation.public_id}/"
        self.assertEqual(self.do(self.admin, url, {"text": "Closed."}).status_code, 403)
        self.assertIsNotNone(organisation.confirmed)
        self.do(self.vera, url, {"text": "The register says it is dissolved."})
        self.assertIsNone(organisation.confirmed)
        self.assertIn("dissolved", mail.outbox[-1].body)
        page = Client().get(f"/verify/o/{organisation.public_id}/")
        self.assertEqual(page.status_code, 410)
        self.assertNotContains(page, "Nordfertigung", status_code=410)
        self.assertEqual(Client().get(f"/v1/verify/organisations/{organisation.public_id}").status_code, 404)


    def test_what_is_taken_back_does_not_come_back_with_one_click(self):
        organisation = self.confirmed()
        case = self.renewal(organisation)
        services.record_entry(case, self.vera, **ENTRY)
        self.assertEqual(services.open_questions(case), [])
        services.withdraw(organisation, self.viktor, "Proven fraud.")
        self.assertEqual(self.state(case), Case.LAPSED)
        self.refused("nothing in it changes", services.confirm, case, self.vera)
        self.assertIsNone(organisation.confirmed)


class VatTests(VerifyCase):
    def test_a_vat_id_of_another_name_is_a_mismatch_and_proves_nothing(self):
        with vies_says(valid=True, name="SUEDHOLZ AG"):
            case = self.ask(vat_id="ATU12345678", country="AT")
        self.assertIsNone(case.organisation.proof(Proof.VAT))
        page = self.as_(self.vera).get(f"/operator/verify/{case.public_id}/")
        self.assertContains(page, "belongs to another name")
        self.assertContains(page, "SUEDHOLZ AG")
        self.assertEqual(self.state(case), Case.OPERATOR)
        # The record has the name VIES has: it was the application that was wrong.
        services.record_entry(case, self.vera, **{**ENTRY, "name": "Suedholz AG"})
        self.assertIsNotNone(case.organisation.proof(Proof.VAT))
        services.record_entry(case, self.vera, **ENTRY)
        self.assertIsNone(case.organisation.proof(Proof.VAT))

    def test_vies_out_of_reach_refuses_nobody_and_is_asked_again(self):
        case = self.ask(vat_id="DE123456789")
        organisation = case.organisation
        organisation.refresh_from_db()
        self.assertEqual((organisation.vat_answer["state"], self.state(case)), ("none", Case.OPERATOR))
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "does not answer at the moment")
        call_command("verify", "maintain", stdout=io.StringIO())
        self.assertEqual(self.state(case), Case.OPERATOR)
        with vies_says(valid=True, name="Nordfertigung GmbH"):
            call_command("verify", "maintain", stdout=io.StringIO())
        self.assertIsNotNone(organisation.proof(Proof.VAT))
        # An answer that says nothing plainly is no answer.
        for said in ({"valid": "yes"}, {"errorWrappers": [{"error": "MS_UNAVAILABLE"}]}, {}):
            self.assertEqual(vies.read(said, organisation)["state"], "none", said)
        self.assertEqual(vies.read({"isValid": False}, organisation)["state"], "invalid")

    def test_a_country_that_does_not_say_whose_it_is(self):
        with vies_says(valid=True, name="---", address="---"):
            case = self.ask(vat_id="DE123456789")
        organisation = case.organisation
        self.assertIsNone(organisation.proof(Proof.VAT))
        ours = f"/operator/verify/{case.public_id}/"
        self.assertContains(self.as_(self.vera).get(ours), "does not say whose it is")
        self.do(self.vera, ours, {"action": "vat", "vat-text": "It stands in the imprint of the proven website."})
        proof = organisation.proof(Proof.VAT)
        self.assertEqual((proof.method, "imprint" in json.dumps(proof.facts), proof.sealed[:3]), ("operator", False, "v1$"))
        self.assertNotContains(self.as_(self.vera).get(ours), "imprint of the proven")
        self.assertContains(self.do(self.vera, ours + "notes/"), "It stands in the imprint of the proven website.")
        # Asked again: the same answer lets the operator's word stand, no answer changes nothing, "invalid" ends it.
        with vies_says(valid=True, name="---"):
            services.look_up_vat(organisation)
        services.look_up_vat(organisation)
        self.assertIsNotNone(organisation.proof(Proof.VAT))
        with vies_says(valid=False):
            services.look_up_vat(organisation)
        self.assertIsNone(organisation.proof(Proof.VAT))
        self.assertFalse(Proof.objects.exclude(sealed="").exists())   # what was noted goes with it

    def test_what_is_sent_to_vies(self):
        with mock.patch("urllib.request.urlopen") as opened, override_settings(SELLER_VAT_ID="DE 111 111 111"):
            read = opened.return_value.__enter__.return_value.read
            read.return_value = b'{"valid": true, "name": "X"}'
            self.assertEqual(ASK_VIES("ATU12345678"), {"valid": True, "name": "X"})
            self.assertEqual(json.loads(opened.call_args[0][0].data),
                             {"countryCode": "AT", "vatNumber": "U12345678", "requesterMemberStateCode": "DE", "requesterNumber": "111111111"})
            # What is no answer is none, whatever came.
            for came in (b"<html>", b"[]", b""):
                read.return_value = came
                self.assertIsNone(ASK_VIES("ATU12345678"))
            opened.side_effect = OSError("unreachable")
            self.assertIsNone(ASK_VIES("ATU12345678"))


class SealedTests(VerifyCase):
    """Who opens what is sealed, and what the database shows without the key."""

    def test_only_a_verifier_with_a_second_factor_opens_it_and_it_is_logged(self):
        case = self.ask()
        proof = self.meet(case)
        url = f"/operator/verify/{case.public_id}/person/"
        bare = self.operator("bea@example.org", "Bea", factor=False)
        for wrong in (self.admin, self.operator("ada@example.org", "Ada", "auditor")):
            page = self.do(wrong, url, {"proof": proof.pk}, follow=True)
            self.assertNotContains(page, "Dana Beispiel", status_code=403)
        page = self.do(bare, url, {"proof": proof.pk}, follow=True)
        self.assertNotContains(page, "Dana Beispiel")
        self.assertContains(page, "two-factor sign-in")
        self.assertEqual(self.do(self.dana, url, {"proof": proof.pk}).status_code, 403)
        self.assertEqual(self.as_(self.vera).get(url).status_code, 405)
        self.assertFalse(AuditEntry.objects.filter(action="verify.open").exists())
        self.assertNotContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "Dana Beispiel")
        for _ in range(2):
            self.assertContains(self.do(self.vera, url, {"proof": proof.pk}), "Dana Beispiel")
        rows = AuditEntry.objects.filter(action="verify.open")
        self.assertEqual([(row.actor, row.target, row.detail["account"]) for row in rows], [(self.vera, case.public_id, self.dana.pk)] * 2)
        two_factor.TwoFactor.objects.filter(user=self.vera).delete()
        self.assertNotContains(self.do(self.vera, url, {"proof": proof.pk}, follow=True), "Dana Beispiel")
        self.assertFalse(allowed("admin", services.PERMISSION))

    def test_it_opens_for_an_open_case_about_that_person_only(self):
        case = self.ask()
        proof = self.meet(case)
        eve = self.person("eve@example.org", "Eve")
        other = self.ask(eve)
        self.refused("not in this case", services.open_person, other, self.vera, proof)
        services.refuse(case, self.vera, "No.")
        self.refused("nothing in it changes", services.open_person, case, self.vera, proof)

    def test_what_was_noted_about_people_is_sealed_as_well(self):
        case = self.ask()
        services.record_entry(case, self.vera, **ENTRY)
        services.decide_acting(case, self.vera, "register", "Line 4: Dana Beispiel, acts alone.")
        ours = f"/operator/verify/{case.public_id}/"
        self.assertNotContains(self.as_(self.vera).get(ours), "Dana Beispiel")
        self.assertNotContains(self.do(self.admin, ours + "notes/", follow=True), "Dana Beispiel", status_code=403)
        self.assertFalse(AuditEntry.objects.filter(action="verify.open_notes").exists())
        page = self.do(self.vera, ours + "notes/")
        self.assertContains(page, "Managing director: Dana Beispiel")
        self.assertContains(page, "Line 4: Dana Beispiel, acts alone.")
        self.assertEqual(AuditEntry.objects.filter(action="verify.open_notes", actor=self.vera).count(), 1)
        # Written down anew, what was there before is gone; and it goes with the person's identity check.
        services.record_entry(case, self.vera, **ENTRY)
        self.assertEqual(Proof.objects.filter(kind=Proof.REGISTERED).exclude(sealed="").count(), 1)
        services.withdraw_identity(self.dana)
        self.assertFalse(Proof.objects.exclude(sealed="").exists() or Representative.objects.exclude(sealed="").exists())

    def test_a_paper_opens_for_a_verifier_only(self):
        case = self.ask(how="authority")
        services.send_paper(case, self.dana, SimpleUploadedFile("a.pdf", PDF))
        paper = Evidence.objects.get()
        kept = (self.folder / "verify" / paper.file_id).read_bytes()
        self.assertNotIn(b"Dana", kept)
        url = f"/operator/verify/{case.public_id}/paper/{paper.pk}/"
        for wrong, answer in ((self.admin, 403), (self.operator("bea@example.org", "Bea", factor=False), 302)):
            self.assertEqual(self.do(wrong, url).status_code, answer)
        self.assertEqual(self.do(self.vera, url).content, PDF)
        self.assertEqual(AuditEntry.objects.filter(action="verify.open_paper").count(), 1)
        self.assertContains(self.do(self.dana, f"/verify/case/{case.public_id}/", {"action": "paper", "paper-file": SimpleUploadedFile("a.exe", b"MZ....")}), "is a PDF")

    def test_a_large_paper_touches_no_disk_before_it_is_encrypted(self):
        case = self.ask(how="authority")
        url = f"/verify/case/{case.public_id}/"
        large = PDF + b"x" * (3 * 1024 * 1024)
        with mock.patch("django.core.files.uploadhandler.TemporaryUploadedFile", side_effect=AssertionError("written to the disk")):
            self.do(self.dana, url, {"action": "paper", "paper-file": SimpleUploadedFile("a.pdf", large)})
        self.assertEqual(services.open_paper(case, self.vera, Evidence.objects.get().pk)[1], large)
        self.assertNotIn(b"Dana", next((self.folder / "verify").iterdir()).read_bytes())
        answer = self.do(self.dana, url, {"action": "paper", "paper-file": SimpleUploadedFile("b.pdf", PDF + b"x" * (10 * 1024 * 1024))})
        self.assertContains(answer, "at most 10 MB")
        self.assertEqual(Evidence.objects.count(), 1)

    def test_the_page_that_takes_papers_still_asks_for_the_forms_token(self):
        case = self.ask(how="authority")
        url = f"/verify/case/{case.public_id}/"
        client = Client(enforce_csrf_checks=True)
        client.force_login(self.dana)
        self.assertEqual(client.post(url, {"action": "take_back"}).status_code, 403)
        self.assertTrue(self.state(case) in Case.OPEN)
        token = re.search(r'name="csrfmiddlewaretoken" value="(\w+)"', client.get(url).content.decode()).group(1)
        self.assertEqual(client.post(url, {"action": "take_back", "csrfmiddlewaretoken": token}).status_code, 302)
        self.assertEqual(self.state(case), Case.LAPSED)

    def test_no_log_has_what_somebody_typed(self):
        with self.assertLogs("ultrastore_portal", "INFO") as logs:
            case = self.ready(kind="trader", name="Dana Beispiel", domain="dana-beispiel.example", entry={"name": "Dana Beispiel", "register": "Gewerbeamt Olpe, Dana Beispiel"})
            self.do(self.dana, f"/verify/manage/{case.organisation.public_id}/", {"action": "check_domain"})
        services.set_domain(case.organisation, self.dana, "beispiel-dana.example")
        said = "\n".join([*logs.output, *(json.dumps(row) for row in AuditEntry.objects.filter(action__startswith="verify.").values("target", "detail"))]).lower()
        self.assertIn("was not read", said)
        for word in ("beispiel", "olpe", "hrb"):
            self.assertNotIn(word, said)

    def test_nothing_shows_a_name_or_a_birthday_without_the_key(self):
        organisation = self.confirmed(vat_id="DE123456789")
        with connections[alias()].cursor() as cursor:
            for table in [name for name in connections[alias()].introspection.table_names() if name.startswith("verify_")]:
                if table == "verify_proof":
                    cursor.execute("SELECT facts, sealed, person_hash FROM verify_proof WHERE kind = 'identity'")
                else:
                    cursor.execute(f"SELECT * FROM {table}")   # noqa: S608 - a name of ours
                said = repr(cursor.fetchall())
                for secret in ("Dana Beispiel", "Beispiel, Dana", "1980", "17.05"):
                    self.assertNotIn(secret, said, table)
        log = json.dumps(list(AuditEntry.objects.filter(action__startswith="verify.").values("target", "detail")))
        self.assertNotIn("Beispiel", log)
        self.assertNotIn("1980", log)
        with override_settings(VERIFY_KEY=""):
            open_case = self.ask(self.person("eve@example.org", "Eve"), name="Suedholz AG")
            # What needs no name works: the mark, the queue, a letter, a decision.
            self.assertEqual(Client().get(f"/verify/o/{organisation.public_id}/").status_code, 200)
            self.assertContains(self.as_(self.vera).get("/operator/verify/"), "no key")
            self.refused("not kept unsealed", services.record_entry, open_case, self.vera, **{**ENTRY, "number": "HRB 5"})
            services.record_entry(open_case, self.vera, **{**ENTRY, "number": "HRB 5", "said": ""})
            services.enter_code(open_case, User.objects.get(email="eve@example.org"), self.letter(open_case))
            self.refused("Nobody can be checked", services.ask_for_call, open_case, User.objects.get(email="eve@example.org"), "Monday")
            again = self.ask()
            identity = services.identity_of(self.dana.pk)
            self.assertIsNotNone(identity)
            self.refused("no key", services.open_person, again, self.vera, identity)
            services.withdraw(organisation, self.vera, "Over.")
        with override_settings(VERIFY_KEY="6b" * 32):
            self.assertIsNone(services.open_person(again, self.vera, identity))
        self.assertEqual(services.open_person(again, self.vera, identity), {"first": "Dana", "surname": "Beispiel", "birthday": "1980-05-17", "name": "Dana Beispiel"})

    def test_a_sealed_value_opens_only_where_it_belongs(self):
        value = seal.seal("person one", b"Dana")
        self.assertEqual(seal.unseal("person one", value), b"Dana")
        self.assertIsNone(seal.unseal("person two", value))
        kind, nonce, body = value.split("$")
        for part in (nonce, body):   # one bit of it changed, whichever, and it does not open
            for bit in range(len(part) * 4):
                changed = f"{int(part, 16) ^ (1 << bit):0{len(part)}x}"
                self.assertIsNone(seal.unseal("person one", "$".join((kind, changed, body) if part is nonce else (kind, nonce, changed))))
        self.assertIsNone(seal.unseal("person one", ""))

    def test_one_person_with_two_accounts_is_shown_and_not_refused(self):
        self.meet(self.ask())
        eve = self.person("eve@example.org", "Eve")
        case = self.ask(eve)
        proof = self.meet(case, name="beispiel  DANA")
        self.assertEqual(services.same_person(proof), [self.dana.pk])
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "The same name and birthday")

    def test_no_child_and_no_document_past_its_day(self):
        case = self.ask()
        today = timezone.localdate()
        services.ask_for_call(case, self.dana, "Now")
        services.set_call(case, self.vera, timezone.now() + dt.timedelta(hours=1), "https://call.example/")
        given = {"first": "", "surname": "Dana", "document": "passport", "country": "DE", "expires": today + dt.timedelta(days=100)}
        self.refused("18 or older", services.record_call, case, self.vera, **given, birthday=today.replace(year=today.year - 17, day=1))
        self.refused("no longer valid", services.record_call, case, self.vera, **{**given, "expires": today - dt.timedelta(days=1)}, birthday=dt.date(1980, 1, 1))
        self.assertEqual(turns(dt.date(2008, 2, 29), 18), dt.date(2026, 3, 1))
        proof = services.record_call(case, self.vera, **{**given, "expires": dt.date(today.year + 30, 1, 1)}, birthday=dt.date(1980, 1, 1))
        self.assertEqual(proof.valid_until.year, today.year + 10)


class DomainTests(VerifyCase):
    def test_a_file_on_the_website_proves_the_domain(self):
        case = self.ask(domain="nordfertigung.example")
        organisation = case.organisation
        url = f"/verify/manage/{organisation.public_id}/"
        line = domain.line(organisation)
        self.assertContains(self.as_(self.dana).get(url), line)
        self.assertContains(self.do(self.dana, url, {"action": "check_domain"}, follow=True), "not in a test")
        with mock.patch.object(domain, "fetch", return_value="something else\n"):
            self.assertContains(self.do(self.dana, url, {"action": "check_domain"}, follow=True), "is not in it")
        self.assertIsNone(organisation.proof(Proof.DOMAIN))
        with mock.patch.object(domain, "fetch", return_value=f"# hello\n {line} \n") as fetched:
            self.do(self.dana, url, {"action": "check_domain"})
        self.assertEqual(fetched.call_args[0], ("nordfertigung.example",))
        self.assertIsNotNone(organisation.proof(Proof.DOMAIN))
        self.assertEqual(self.as_(self.person("eve@example.org", "Eve")).get(url).status_code, 404)
        self.do(self.dana, url, {"action": "domain", "domain-domain": "other.example"})
        self.assertIsNone(organisation.proof(Proof.DOMAIN))

    def test_the_portal_does_not_go_where_it_should_not(self):
        for typed, kept in (("https://www.Example.org/a?b", "example.org"), ("müller.example", "xn--mller-kva.example"), ("localhost", ""), ("10.0.0.1", ""),
                            ("[::1]", ""), ("exa mple.org", ""), ("a@b.org", ""), ("example.org:8080", ""), ("", "")):
            self.assertEqual(domain.clean(typed), kept, typed)
        for found in (["10.0.0.7"], ["127.0.0.1"], ["169.254.169.254"], ["::1"], ["93.184.216.34", "192.168.0.1"], ["fd00::1"], ["100.64.0.1"], ["64:ff9b::a00:7"], ["::ffff:10.0.0.7"], ["224.0.0.1"]):
            with mock.patch("socket.getaddrinfo", return_value=[(2, 1, 6, "", (address, 443)) for address in found]):
                with self.assertRaises(domain.NotReached):
                    domain.address_of("inside.example")
        with mock.patch("socket.getaddrinfo", return_value=[(2, 1, 6, "", ("93.184.216.34", 443))]):
            self.assertEqual(domain.address_of("example.org"), "93.184.216.34")

    def test_a_site_that_never_finishes_is_left(self):
        """The socket's timeout begins anew with every byte: a site that
        sends one now and then would hold a worker for as long as it likes."""
        ok = b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\n"
        with web_server(self.folder, lambda send: send(ok + b"ultraverify=abc\n")) as (port, context):
            self.assertEqual(domain.read("localhost", "127.0.0.1", port, context), "ultraverify=abc\n")
            with self.assertRaisesMessage(domain.NotReached, "no certificate a browser would accept"):
                domain.read("localhost", "127.0.0.1", port)

        def one_byte_at_a_time(send):
            send(ok)
            while True:
                send(b"x")

        def still_thinking(send):
            while True:
                send(b"HTTP/1.1 100 Continue\r\n\r\n")

        for says in (one_byte_at_a_time, still_thinking):
            with web_server(self.folder, says) as (port, context), mock.patch.object(domain, "SECONDS", 0.5):
                began = time.monotonic()
                with self.assertRaisesMessage(domain.NotReached, "took too long to answer"):
                    domain.read("localhost", "127.0.0.1", port, context)
                self.assertLess(time.monotonic() - began, 5)


class PeopleTests(VerifyCase):
    """Who acts for a confirmed organisation, and what ends with whom."""

    def invite(self, organisation, by, email: str) -> str:
        self.do(by, f"/verify/manage/{organisation.public_id}/", {"action": "invite", "invite-email": email})
        return re.search(r"/verify/join/(\w+)/", mail.outbox[-1].body).group(0)

    def test_an_invited_person_acts_once_their_identity_is_checked(self):
        organisation = self.confirmed()
        eve = self.person("eve@example.org", "Eve")
        link = self.invite(organisation, self.dana, "eve@example.org")
        self.assertContains(self.as_(eve).get(link), "Act for Nordfertigung GmbH")
        self.do(eve, link)
        self.assertFalse(Invitation.objects.exists())
        case = Case.objects.get(account=eve.pk)
        self.assertFalse(services.may_act(eve.pk, organisation.public_id))
        self.assertEqual(self.as_(eve).get(f"/verify/case/{case.public_id}/").status_code, 200)
        self.assertEqual(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/").status_code, 200)
        self.assertEqual(self.as_(eve).get(f"/verify/manage/{organisation.public_id}/").status_code, 404)
        self.refused("no organisation to look up", services.record_entry, case, self.vera, **ENTRY)
        self.meet(case, name="Eve Muster")
        self.assertEqual((self.state(case), services.may_act(eve.pk, organisation.public_id)), (Case.CONFIRMED, True))
        # Whoever was added adds nobody and takes nobody off.
        self.refused("Only somebody whose authority we checked", services.invite, organisation, eve, "x@example.org")
        self.refused("Only somebody whose authority we checked", services.end_representative, organisation, eve, self.dana.pk)
        self.refused("left with nobody", services.end_representative, organisation, self.dana, self.dana.pk)
        services.end_representative(organisation, self.dana, eve.pk)
        self.assertFalse(services.may_act(eve.pk, organisation.public_id))
        self.assertEqual(self.as_(eve).get(link).status_code, 404)

    def test_an_invitation_runs_out(self):
        organisation = self.confirmed()
        link = self.invite(organisation, self.dana, "eve@example.org")
        Invitation.objects.update(created=timezone.now() - dt.timedelta(days=15))
        self.assertEqual(self.as_(self.person("eve@example.org", "Eve")).get(link).status_code, 404)
        services.maintain()
        self.assertFalse(Invitation.objects.exists())

    def test_an_invitation_is_good_for_the_address_it_went_to(self):
        organisation = self.confirmed()
        link = self.invite(organisation, self.dana, "Eve@Example.org")
        mallory = self.person("mallory@example.org", "Eve")
        self.meet(services.ask_for_identity(mallory), name="Mallory Muster", birthday=dt.date(1990, 1, 2))
        self.assertContains(self.do(mallory, link, follow=True), "went to another address")
        self.assertFalse(services.may_act(mallory.pk, organisation.public_id))
        eve = self.person("eve@example.org", "Eve")
        self.do(eve, link)
        self.meet(Case.objects.get(account=eve.pk), name="Eve Muster")
        self.assertTrue(services.may_act(eve.pk, organisation.public_id))
        told = [message.body for message in mail.outbox if "somebody acts for" in message.subject]
        self.assertEqual((len(told), "eve@example.org" in told[0]), (1, True))

    def test_an_invitation_is_taken_back(self):
        organisation = self.confirmed()
        url = f"/verify/manage/{organisation.public_id}/"
        eve = self.helper(organisation)
        link = self.invite(organisation, self.dana, "x@example.org")
        row = Invitation.objects.get()
        for wrong in ("", "\u00b2", "abc"):
            self.assertEqual(self.do(self.dana, url, {"action": "uninvite", "uninvite-invitation": wrong}).status_code, 302)
            self.assertEqual(self.do(self.dana, url, {"action": "end", "end-account": wrong}).status_code, 302)
        self.do(eve, url, {"action": "uninvite", "uninvite-invitation": row.pk})   # whoever was added takes none back
        self.assertTrue(Invitation.objects.exists())
        self.assertContains(self.as_(self.dana).get(url), "Take back")
        self.do(self.dana, url, {"action": "uninvite", "uninvite-invitation": row.pk})
        self.assertFalse(Invitation.objects.exists())
        self.assertEqual(self.as_(self.person("x@example.org", "X")).get(link).status_code, 404)

    def test_an_invitation_ends_with_whoever_sent_it(self):
        organisation = self.confirmed()
        Representative.objects.create(organisation=organisation, account=self.person("max@example.org", "Max").pk, basis=Representative.AUTHORITY, by=self.vera.pk)
        link = self.invite(organisation, self.dana, "eve@example.org")
        services.end_representative(organisation, self.dana, self.dana.pk)
        eve = self.person("eve@example.org", "Eve")
        self.assertEqual(self.as_(eve).get(link).status_code, 404)
        self.assertEqual(self.do(eve, link).status_code, 404)

    def test_another_person_on_the_account_acts_for_nobody(self):
        organisation = self.confirmed()
        Proof.objects.filter(kind=Proof.IDENTITY).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        case = services.ask_for_identity(self.dana)
        self.refused("Say whether this is the same person", self.meet, case, name="Eve Fremd", birthday=dt.date(1999, 1, 1))
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "This account was checked before")
        self.assertTrue(services.may_act(self.dana.pk, organisation.public_id))
        self.assertEqual(json.loads(seal.unseal("person " + Proof.objects.get(kind=Proof.IDENTITY).seal_id, Proof.objects.get(kind=Proof.IDENTITY).sealed))["surname"], "Beispiel")
        self.meet(case, name="Eve Fremd", birthday=dt.date(1999, 1, 1), before="other")
        self.assertFalse(services.may_act(self.dana.pk, organisation.public_id))
        self.assertIsNone(organisation.confirmed)
        # The first check of an account has nothing to compare with.
        first = self.ask(self.person("x@example.org", "X"))
        services.ask_for_call(first, User.objects.get(email="x@example.org"), "Tomorrow")
        services.set_call(first, self.vera, timezone.now() + dt.timedelta(days=1), "https://call.example/room")
        page = self.as_(self.vera).get(f"/operator/verify/{first.public_id}/")
        self.assertContains(page, "write down what the document says")
        self.assertNotContains(page, "This account was checked before")

    def test_what_was_noted_stays_when_a_helper_takes_their_check_back(self):
        organisation = self.confirmed()
        eve = self.helper(organisation)
        services.withdraw_identity(eve)
        self.assertIsNotNone(organisation.confirmed)
        self.assertNotEqual(organisation.record.sealed, "")
        self.assertNotEqual(Representative.objects.get(account=self.dana.pk).sealed, "")

    def test_a_person_takes_their_check_back(self):
        organisation = self.confirmed()
        self.do(self.dana, "/verify/proofs/identity/delete/")
        self.assertFalse(Proof.objects.filter(kind=Proof.IDENTITY).exists())
        self.assertIsNone(organisation.confirmed)
        self.assertEqual(services.acts_for(self.dana.pk), [])

    def test_the_organisation_ends_it_itself(self):
        organisation = self.confirmed()
        self.do(self.dana, f"/verify/manage/{organisation.public_id}/", {"action": "leave"})
        self.assertIsNone(organisation.confirmed)
        self.assertEqual(self.as_(self.dana).get(f"/verify/manage/{organisation.public_id}/").status_code, 404)

    def test_a_person_who_sells_alone(self):
        self.do(self.dana, "/verify/identity/")
        case = Case.objects.get()
        self.assertEqual((case.organisation, [question.key for question in services.questions(case)]), (None, ["identity"]))
        self.assertContains(self.as_(self.dana).get(f"/verify/case/{case.public_id}/"), "Ask for the call")
        self.assertContains(self.as_(self.vera).get(f"/operator/verify/{case.public_id}/"), "A person's identity")
        self.refused("never ask for a picture", services.send_paper, case, self.dana, SimpleUploadedFile("p.pdf", PDF))
        self.meet(case)
        self.assertEqual((self.state(case), services.identified(self.dana.pk)), (Case.CONFIRMED, True))
        self.refused("checked already", services.ask_for_identity, self.dana)
        # Its last weeks: another call, and the name before goes with the new one.
        Proof.objects.update(valid_until=timezone.localdate() + dt.timedelta(days=30))
        again = services.ask_for_identity(self.dana)
        self.assertTrue(again.is_open)
        self.refused("Say whether this is the same person", self.meet, again, name="Dana Neuname")
        self.meet(again, name="Dana Neuname", before="same")
        self.assertEqual((self.state(again), Proof.objects.filter(kind=Proof.IDENTITY).count()), (Case.CONFIRMED, 1))


class LeavingTests(VerifyCase):
    def test_an_erased_account_leaves_nothing_behind(self):
        organisation = self.confirmed(kind="school", how="authority")
        second = self.ask(how="authority", name="Suedholz AG")
        services.send_paper(second, self.dana, SimpleUploadedFile("a.pdf", PDF))
        services.ask(second, self.vera, "Who signed it?")
        with self.committed():
            closure.erase(self.dana)
        account = self.dana.pk
        self.assertFalse(Proof.objects.filter(account=account).exists() or Case.objects.filter(account=account).exists()
                         or Representative.objects.filter(account=account).exists() or Evidence.objects.exists() or Message.objects.exists() or Call.objects.exists())
        self.assertFalse(Representative.objects.exclude(sealed="").exists() or Proof.objects.exclude(sealed="").exists() or Proof.objects.exclude(person_hash="").exists())
        self.assertEqual(list((self.folder / "verify").iterdir()), [])
        # The school's entry stays; nobody acts for it, so it is not confirmed any more. What was never confirmed is gone.
        self.assertIsNone(organisation.confirmed)
        self.assertEqual(list(Organisation.objects.all()), [organisation])

    def test_a_trader_goes_with_the_account(self):
        self.confirmed(kind="trader")
        closure.erase(self.dana)
        self.assertFalse(Organisation.objects.exists() or Proof.objects.exists() or Case.objects.exists() or Letter.objects.exists())

    def test_a_trader_stays_when_a_helper_goes(self):
        organisation = self.confirmed(kind="trader")
        eve = self.helper(organisation)
        closure.erase(eve)
        self.assertIsNotNone(organisation.confirmed)
        self.assertTrue(services.may_act(self.dana.pk, organisation.public_id))
        self.assertFalse(Representative.objects.filter(account=eve.pk).exists() or Proof.objects.filter(account=eve.pk).exists() or Case.objects.filter(account=eve.pk).exists())
        closure.erase(self.dana)
        self.assertFalse(Organisation.objects.exists())

    def test_nothing_is_left_in_what_belongs_to_others(self):
        organisation = self.confirmed()
        eve = self.helper(organisation)
        case = self.renewal(organisation)
        self.refused("nobody new asks to act", services.send_paper, case, eve, SimpleUploadedFile("a.pdf", PDF))
        services.ask(case, self.vera, "Who is it now?")
        services.answer_question(case, eve, "It is me, Eve Muster.")
        other = self.confirmed(self.person("max@example.org", "Max"), name="Suedholz AG", entry={"name": "Suedholz AG", "number": "HRB 2"})
        services.invite(other, User.objects.get(email="max@example.org"), "eve@example.org")
        closure.erase(eve)
        self.assertFalse(Message.objects.filter(account=eve.pk).exists() or Message.objects.filter(text__contains="Eve").exists() or Invitation.objects.exists())
        self.assertFalse(services.todo(case).asked)   # the answer counts as given
        self.assertIsNotNone(organisation.confirmed)

    def test_somebody_else_acts_on(self):
        organisation = self.confirmed()
        eve = self.person("eve@example.org", "Eve")
        Representative.objects.create(organisation=organisation, account=eve.pk, basis=Representative.AUTHORITY, by=self.vera.pk)
        closure.erase(self.dana)
        self.assertIsNotNone(organisation.confirmed)
        self.assertTrue(services.may_act(eve.pk, organisation.public_id))

    def test_a_closed_account_keeps_its_proofs_and_loses_its_open_checks(self):
        organisation, case = self.confirmed(), self.ask(name="Suedholz AG")
        closure.close(self.dana)
        self.assertEqual(self.state(case), Case.LAPSED)
        self.assertIsNotNone(organisation.confirmed)


class TimeTests(VerifyCase):
    def test_papers_go_after_fourteen_days_and_silent_cases_after_ninety(self):
        case = self.ask(how="authority")
        with self.committed():
            services.send_paper(case, self.dana, SimpleUploadedFile("a.pdf", PDF))
            services.ask(case, self.vera, "Who signed it?")
        services.maintain()
        self.assertEqual(Evidence.objects.count(), 1)
        fortnight = self.later(15)
        with self.committed():
            self.assertEqual(services.maintain()["papers"], 1)
        self.assertEqual(list((self.folder / "verify").iterdir()), [])
        self.assertIn("your paper was deleted", mail.outbox[-1].subject)
        self.assertEqual(self.state(case), Case.APPLICANT)
        fortnight.stop()
        self.later(91)
        with self.committed():
            self.assertEqual(services.maintain()["lapsed"], 1)
        self.assertEqual(self.state(case), Case.LAPSED)

    def test_a_case_that_waits_for_us_does_not_lapse(self):
        case = self.ask()
        self.later(200)
        services.maintain()
        self.assertEqual(self.state(case), Case.OPERATOR)

    def test_a_vat_id_is_looked_up_again_and_no_answer_ends_nothing(self):
        with vies_says(valid=True, name="Nordfertigung GmbH"):
            organisation = self.confirmed(vat_id="DE123456789")
        self.later(175)
        services.maintain()
        self.assertIsNotNone(organisation.proof(Proof.VAT))
        # Past its day without an answer it is not shown, and still asked for.
        self.later(200)
        services.maintain()
        self.assertIsNone(organisation.proof(Proof.VAT))
        self.assertNotIn("Its VAT id is valid and belongs to it.", services.public(organisation)["checked"])
        with vies_says(valid=True, name="Nordfertigung GmbH"):
            services.maintain()
        self.assertGreater(organisation.proof(Proof.VAT).valid_until, timezone.localdate() + dt.timedelta(days=170))
        self.assertFalse(organisation.cases.filter(purpose=Case.RENEWAL).exists())
        self.later(200 + 178)
        with vies_says(valid=False):
            self.assertEqual(services.maintain()["ended"], 1)
        self.assertIn("The VAT id", organisation.cases.get(purpose=Case.RENEWAL).note)
        self.assertIsNotNone(organisation.confirmed)   # an operator looks at it; nothing ends by itself

    def test_a_confirmation_is_looked_at_again_before_it_ends(self):
        organisation = self.confirmed()
        until = organisation.confirmed.valid_until
        self.assertEqual((until.year, until.month), ((timezone.localdate().year + 2), timezone.localdate().month))
        services.maintain()
        self.assertFalse(organisation.cases.filter(purpose=Case.RENEWAL).exists())
        self.later(680)
        services.maintain()
        services.maintain()
        case = organisation.cases.get(purpose=Case.RENEWAL)
        # The entry has to be read anew; the letter only when the address is another one.
        self.refused("Does it exist?", services.confirm, case, self.vera)
        services.record_entry(case, self.vera, **ENTRY)
        self.assertEqual(services.open_questions(case), [])
        since = organisation.confirmed.facts["since"]
        with self.committed():
            services.confirm(case, self.vera)
        self.assertGreater(organisation.confirmed.valid_until, until)
        self.assertEqual(organisation.confirmed.facts["since"], since)

    def test_with_another_address_whoever_acts_for_it_enters_the_new_code(self):
        organisation = self.confirmed()
        self.later(700)
        services.maintain()
        case = organisation.cases.get(purpose=Case.RENEWAL)
        services.record_entry(case, self.vera, **{**ENTRY, "address": "Nordfertigung GmbH\nNeue Strasse 9\n44789 Bochum"})
        code = self.letter(case)
        self.assertEqual(mail.outbox[-1].to, ["dana@example.org"])
        self.assertContains(self.as_(self.dana).get("/verify/"), "We look at the confirmation again")
        self.do(self.dana, f"/verify/case/{case.public_id}/", {"action": "code", "code-code": code})
        self.assertEqual(services.confirm(case, self.vera).state, Case.CONFIRMED)

    def test_what_is_read_anew_is_shown_once_it_is_confirmed(self):
        organisation = self.confirmed()
        case = self.renewal(organisation)
        services.record_entry(case, self.vera, **{**ENTRY, "name": "Charite Berlin", "number": "N 99"})
        shown = services.mark(organisation.public_id)
        self.assertEqual((shown["name"], shown["number"]), ("Nordfertigung GmbH", "HRB 12345"))
        self.assertContains(Client().get(f"/verify/o/{organisation.public_id}/"), "Nordfertigung GmbH")
        services.confirm(case, self.vera)
        shown = services.mark(organisation.public_id)
        self.assertEqual((shown["name"], shown["number"]), ("Charite Berlin", "N 99"))
        organisation.refresh_from_db()
        self.assertEqual(organisation.name, "Charite Berlin")

    def test_a_trader_under_another_name_applies_anew(self):
        case = self.renewal(self.confirmed(kind="trader"))
        self.refused("somebody else's, or a new application", services.record_entry, case, self.vera, **{**ENTRY, "name": "Max Anders"})
        services.record_entry(case, self.vera, **ENTRY)

    def test_a_confirmation_needs_somebody_whose_check_holds(self):
        organisation = self.confirmed()
        self.helper(organisation)   # whose check holds, and whose authority nobody looked at
        Proof.objects.filter(kind=Proof.IDENTITY, account=self.dana.pk).update(valid_until=timezone.localdate() - dt.timedelta(days=1))
        mail.outbox.clear()
        with self.committed():
            case = self.renewal(organisation)
        self.assertIn("Ask for a new one", mail.outbox[0].body)
        services.record_entry(case, self.vera, **ENTRY)
        self.refused("Does somebody act for it?", services.confirm, case, self.vera)
        self.assertEqual(self.state(case), Case.APPLICANT)
        self.assertContains(self.as_(self.dana).get(f"/verify/case/{case.public_id}/"), "An identity check that holds")
        self.meet(services.ask_for_identity(self.dana))
        self.assertEqual(self.state(case), Case.OPERATOR)
        self.assertEqual(services.confirm(case, self.vera).state, Case.CONFIRMED)

    def test_a_confirmation_nobody_answers_for_ends(self):
        organisation = self.confirmed()
        case = self.renewal(organisation)
        services.record_entry(case, self.vera, **{**ENTRY, "address": "Nordfertigung GmbH\nNeue Strasse 9\n44789 Bochum"})
        self.letter(case)
        self.assertIn("When nobody answers within 90 days, it ends.", mail.outbox[-1].body)
        self.assertContains(self.as_(self.dana).get(f"/verify/case/{case.public_id}/"), "ends when nobody answers for 90 days")
        self.later(89)
        services.maintain()
        self.assertIsNotNone(organisation.confirmed)
        self.later(91)
        with self.committed():
            services.maintain()
        self.assertEqual((self.state(case), organisation.confirmed), (Case.LAPSED, None))
        self.assertEqual(mail.outbox[-1].subject, "UltraVerify: the confirmation is over")

    def test_a_confirmation_past_its_day_is_none(self):
        organisation = self.confirmed()
        self.later(740)
        self.assertIsNone(organisation.confirmed)
        self.assertEqual(Client().get(f"/verify/o/{organisation.public_id}/").status_code, 410)

    def test_a_person_is_told_once_that_their_check_ends(self):
        case = self.ask()
        self.meet(case, expires=timezone.localdate() + dt.timedelta(days=50))
        mail.outbox.clear()
        for _ in range(2):
            with self.committed():
                services.maintain()
        self.assertEqual([message.subject for message in mail.outbox], ["UltraVerify: your identity check ends soon"])


class PublisherTests(VerifyCase):
    def apply(self, user=None, slug: str = "nord") -> Publisher:
        user = user or self.dana
        return store.apply_for_publisher(user, Publisher(slug=slug, name="Nord", support_email=user.email))

    def test_a_new_publisher_is_approved_once_it_is_verified(self):
        publisher = self.apply()
        with self.assertRaises(store.Refused) as raised:
            store.decide_publisher(publisher, self.admin, "approve")
        self.assertIn("Not verified yet", str(raised.exception))
        self.assertContains(self.as_(self.dana).get("/console/"), "/console/verification/")
        self.assertContains(self.as_(self.dana).get("/console/verification/"), "Go to UltraVerify")
        organisation = self.confirmed()
        other = self.confirmed(self.person("eve@example.org", "Eve"), name="Suedholz AG", entry={"name": "Suedholz AG", "number": "HRB 8"})
        self.do(self.dana, "/console/verification/", {"what": other.public_id})
        self.assertFalse(verification.verified(publisher := Publisher.objects.get(pk=publisher.pk)))
        self.do(self.dana, "/console/verification/", {"what": organisation.public_id})
        publisher.refresh_from_db()
        self.assertContains(self.as_(self.admin).get(f"/operator/publishers/{publisher.slug}/"), "Nordfertigung GmbH")
        store.decide_publisher(publisher, self.admin, "approve")
        page = Client().get("/publisher/nord/")
        self.assertContains(page, "Confirmed company")
        self.assertContains(page, f"/verify/o/{organisation.public_id}/")
        services.withdraw(organisation, self.vera, "Over.")
        self.assertNotContains(Client().get("/publisher/nord/"), "Confirmed company")

    def test_the_mark_goes_with_whoever_acts_for_the_organisation(self):
        publisher, organisation = self.apply(), self.confirmed()
        verification.choose(publisher, self.dana, organisation.public_id)
        eve = self.person("eve@example.org", "Eve")
        Representative.objects.create(organisation=organisation, account=eve.pk, basis=Representative.AUTHORITY, by=self.vera.pk)
        self.assertIsNotNone(verification.mark_of(publisher))
        services.end_representative(organisation, eve, self.dana.pk)
        self.assertIsNone(verification.mark_of(publisher))
        self.assertFalse(verification.verified(publisher))

    def test_a_person_is_shown_only_when_they_want_it(self):
        publisher = self.apply()
        self.meet(services.ask_for_identity(self.dana))
        self.do(self.dana, "/console/verification/", {"what": "me"})
        publisher.refresh_from_db()
        self.assertTrue(verification.verified(publisher))
        self.assertIsNone(verification.mark_of(publisher))
        self.do(self.dana, "/console/verification/", {"what": "me", "shown": "on"})
        publisher.refresh_from_db()
        self.assertEqual(verification.mark_of(publisher)["mark"], "Identified person")
        closure.erase(self.dana)
        publisher.refresh_from_db()
        self.assertIsNone(publisher.verified_account)

    def test_those_there_before_have_six_months_and_keep_what_they_have(self):
        with override_settings(VERIFY=False):
            publisher = self.apply()
            store.decide_publisher(publisher, self.admin, "approve")
        self.assertEqual((verification.remind(), verification.remind()), (1, 0))
        self.assertIn("show who you are", mail.outbox[-1].subject)
        self.assertFalse(verification.overdue(publisher))
        real = timezone.now()
        with mock.patch.object(timezone, "now", return_value=real + dt.timedelta(days=160)):
            self.assertEqual((verification.remind(), verification.remind()), (1, 0))
        with mock.patch.object(timezone, "now", return_value=real + dt.timedelta(days=200)):
            publisher.refresh_from_db()
            self.assertTrue(verification.overdue(publisher))
            self.assertTrue(publisher.approved)
            self.assertEqual(Client().get("/publisher/nord/").status_code, 200)
            self.assertEqual(verification.remind(), 0)
        self.assertEqual(Setting.objects.get(key="verify.since").value, timezone.localdate(real).isoformat())

    def test_an_advertiser_is_not_asked(self):
        publisher = self.apply()
        Publisher.objects.filter(pk=publisher.pk).update(advertiser_only=True, state=Publisher.APPROVED)
        self.assertEqual(verification.remind(), 0)


class PageTests(VerifyCase):
    def test_off_there_is_nothing_of_it(self):
        organisation = self.confirmed()
        with override_settings(VERIFY=False):
            for url in ("/verify/", "/verify/new/", f"/verify/o/{organisation.public_id}/", f"/v1/verify/organisations/{organisation.public_id}"):
                self.assertEqual(self.as_(self.dana).get(url).status_code, 404, url)
            self.assertEqual(self.as_(self.vera).get("/operator/verify/").status_code, 404)
            self.assertNotContains(self.as_(self.vera).get("/operator/"), "UltraVerify")
            self.assertNotContains(Client().get("/"), "UltraVerify")
            self.assertEqual(services.acts_for(self.dana.pk), [])
            self.assertNotIn("verify", [group.kind for group in waiting.groups()])

    def test_a_case_is_its_owners(self):
        case = self.ask()
        eve = self.person("eve@example.org", "Eve")
        self.assertEqual(self.as_(eve).get(f"/verify/case/{case.public_id}/").status_code, 404)
        self.assertEqual(self.do(eve, f"/verify/case/{case.public_id}/", {"action": "take_back"}).status_code, 404)
        self.assertEqual(Client().get(f"/verify/case/{case.public_id}/").status_code, 302)
        self.assertEqual(self.as_(self.dana).get(f"/operator/verify/{case.public_id}/").status_code, 403)
        self.do(self.dana, f"/verify/case/{case.public_id}/", {"action": "take_back"})
        self.assertEqual(self.state(case), Case.LAPSED)

    def test_an_admin_opens_nothing_here_and_decides_nothing(self):
        case = self.ask()
        url = f"/operator/verify/{case.public_id}/"
        for page in ("/operator/verify/", "/operator/verify/organisations/", url):
            self.assertEqual(self.as_(self.admin).get(page).status_code, 403, page)
        self.assertNotContains(self.as_(self.admin).get("/operator/"), "/operator/verify/")
        self.assertEqual(self.do(self.admin, url, {"action": "record", **{"record-" + key: value for key, value in ENTRY.items()}}).status_code, 403)
        self.assertIsNone(case.organisation.record)
        self.assertEqual(self.do(self.admin, url + "letter/").status_code, 403)
        self.assertFalse(Letter.objects.exists())
        # Somebody who is both has the verifier's part by being one.
        User.objects.filter(pk=self.admin.pk).update(operator_roles=["admin", "verifier"])
        page = self.as_(self.admin).get(url)
        self.assertContains(page, "data-why-not", msg_prefix="and needs the second factor for it, like every verifier")
        self.assertNotContains(page, 'name="action"')

    def test_what_waits_names_no_person(self):
        self.ask(kind="trader", name="Dana Beispiel")
        services.ask_for_identity(self.person("eve@example.org", "Eve Muster"))
        case = Case.objects.get(purpose=Case.IDENTITY)
        services.ask_for_call(case, User.objects.get(email="eve@example.org"), "Monday")
        found = waiting.describe(self.vera)
        group = next(group for group in found["groups"] if group["kind"] == "verify")
        self.assertEqual((group["count"], group["yours"]), (2, True))
        self.assertNotIn("Dana", json.dumps(found))
        self.assertNotIn("Eve", json.dumps(found))
        self.assertNotIn("verify", [group["kind"] for group in waiting.describe(self.admin)["groups"]], "an admin is not told either")

    def test_the_json_answer(self):
        organisation = self.confirmed()
        answer = Client().get(f"/v1/verify/organisations/{organisation.public_id}")
        said = answer.json()
        self.assertEqual((said["name"], said["register"], said["number"], said["kind"], said["url"]),
                         ("Nordfertigung GmbH", "Amtsgericht Bochum", "HRB 12345", "company", f"{STORE}/verify/o/{organisation.public_id}/"))
        self.assertEqual(answer["Access-Control-Allow-Origin"], "*")
        self.assertNotIn("Werkstrasse", answer.content.decode())
        self.assertNotIn("Beispiel", answer.content.decode())

    def test_the_command(self):
        out = io.StringIO()
        call_command("verify", "check", stdout=out)
        self.assertIn("Everything UltraVerify needs is there.", out.getvalue())
        TwoFactor.objects.all().delete()
        out = io.StringIO()
        call_command("verify", "check", stdout=out)
        self.assertIn("nobody can decide", out.getvalue())
        with vies_says(valid=True, name="X GmbH"):
            call_command("verify", "vat", "DE 123 456 789", "X", stdout=out)
        self.assertIn("understood as: valid", out.getvalue())


@override_settings(ALLOWED_HOSTS=["store.ultraos.eu", "account.ultraos.eu", "verify.ultraos.eu"])
class HostTests(VerifyCase):
    """UltraVerify at an address of its own, beside the store and the account."""

    def setUp(self):
        super().setUp()
        override = override_settings(ACCOUNT_URL=ACCOUNT, VERIFY_URL=VERIFY, OIDC_KEY_FILE="", OIDC_SUBJECT_SECRET="")
        override.enable()
        self.addCleanup(override.disable)
        self.hosts = {url: Client(HTTP_HOST=url.split("//")[1], secure=True) for url in (STORE, ACCOUNT, VERIFY)}
        for client in self.hosts.values():
            client.defaults["wsgi.url_scheme"] = "https"
        self.at = self.hosts[VERIFY]

    def follow(self, url: str, answer):
        """Redirects followed from host to host, as a browser does."""
        for _ in range(12):
            if answer.status_code not in (301, 302):
                return url, answer
            target = answer["Location"]
            for root, client in self.hosts.items():
                if target.startswith(root):
                    url, target = root, target[len(root):]
            answer = self.hosts[url].get(target, secure=True)
        self.fail("round and round")

    def test_each_host_answers_its_own(self):
        organisation = self.confirmed()
        page = f"/o/{organisation.public_id}/"
        self.assertContains(self.at.get(page, secure=True), "Confirmed company")
        self.assertEqual(self.hosts[STORE].get("/verify" + page, secure=True)["Location"], VERIFY + page)
        self.assertEqual(services.mark(organisation.public_id)["url"], VERIFY + page)
        self.assertEqual(self.hosts[STORE].post("/verify/new/", secure=True).status_code, 404)
        for url in ("/console/", "/operator/", "/apps/", "/oauth/jwks", "/admin/"):
            self.assertEqual(self.at.get(url, secure=True).status_code, 404, url)
        self.assertEqual(self.hosts[ACCOUNT].get(page, secure=True).status_code, 404)
        self.assertEqual(self.at.get("/healthz", secure=True).status_code, 200)
        self.assertEqual(self.at.get(f"/v1/verify/organisations/{organisation.public_id}", secure=True).status_code, 200)

    def test_signing_in_goes_through_the_account_and_back(self):
        for account_url in (ACCOUNT, ""):   # the account on a host of its own, and on the store's
            with self.subTest(account=account_url), override_settings(ACCOUNT_URL=account_url):
                for client in self.hosts.values():
                    client.cookies.clear()
                url, page = self.follow(VERIFY, self.at.get("/new/", secure=True))
                self.assertEqual(url, account_url or STORE)
                sent = page.wsgi_request.get_full_path()
                url, page = self.follow(url, self.hosts[url].post(sent, {"username": "dana@example.org", "password": PASSWORD}, secure=True))
                self.assertEqual((url, page.wsgi_request.path, page.wsgi_request.user), (VERIFY, "/new/", self.dana))
                self.assertContains(page, "UltraVerify")
                self.assertNotContains(page, "Developer console")
                url, page = self.follow(VERIFY, self.at.post("/account/signout/", secure=True))
                self.assertEqual((url, page.wsgi_request.path, page.wsgi_request.user.is_authenticated), (VERIFY, "/", False))


class RaceTests(Helpers, TransactionTestCase):
    def setUp(self):
        self.people()
        super().setUp()

    def committed(self):
        return nullcontext()

    @skipUnlessDBFeature("has_select_for_update")   # SQLite has one writer at a time, and no such race
    def test_confirmed_while_the_person_takes_their_check_back(self):
        """Whichever is first: nobody is confirmed whom nobody acts for."""
        case = self.ready()
        deciding, said, twin = threading.Event(), [], services.twin

        def slowly(organisation):
            deciding.set()
            time.sleep(1)
            return twin(organisation)

        def run(call, *args):
            def go():
                try:
                    said.append(call(*args))
                except Exception as error:   # noqa: BLE001 - it is looked at below
                    said.append(error)
                finally:
                    connections.close_all()
            thread = threading.Thread(target=go)
            thread.start()
            return thread

        with mock.patch.object(services, "twin", slowly):
            confirming = run(services.confirm, case, self.vera)
            self.assertTrue(deciding.wait(10))
            taking_back = run(services.withdraw_identity, self.dana)
            confirming.join(20)
            taking_back.join(20)
        self.assertEqual([one for one in said if isinstance(one, Exception)], [])
        organisation = Organisation.objects.get()
        self.assertEqual((self.state(case), organisation.confirmed, services.mark(organisation.public_id)), (Case.CONFIRMED, None, None))
        self.assertFalse(organisation.representatives.filter(ended_at__isnull=True).exists())


class NameTests(TestCase):
    def test_the_same_name_written_differently(self):
        for first, second in (("Nordfertigung GmbH", "NORDFERTIGUNG  G.m.b.H."), ("Müller & Söhne KG", "Mueller und Soehne"), ("Förderverein Kita e. V.", "Foerderverein Kita e.V."),
                              ("Acme S.r.l.", "ACME SRL")):
            if "und" in second:
                self.assertFalse(names.same(first, second))   # "&" is no word: an operator decides
            else:
                self.assertTrue(names.same(first, second), (first, second, names.core(first), names.core(second)))
        self.assertFalse(names.same("Nordfertigung GmbH", "Suedfertigung GmbH"))
        self.assertFalse(names.same("", ""))
        self.assertTrue(names.close(names.drawn("Nordfertigung GmbH"), names.drawn("Nordfertigunq AG")))
        self.assertTrue(names.close(names.drawn("Paypal"), names.drawn("Pаypal")))   # the second has a Cyrillic letter
        self.assertFalse(names.close(names.drawn("Nordfertigung"), names.drawn("Suedholz")))
