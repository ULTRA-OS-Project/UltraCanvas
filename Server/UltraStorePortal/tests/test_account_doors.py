"""UltraShield at the account's doors: making an account, the confirmation
link again and a new password are counted in the database - few mails to one
address, a household's requests free for a network, then a puzzle with each,
and an end."""

from __future__ import annotations

import datetime as dt
import subprocess
from pathlib import Path

from django.core import mail
from django.test import override_settings
from django.utils import timezone

from ultrastore_portal.accounts import shield
from ultrastore_portal.accounts.models import Counted

from .test_portal import PASSWORD, PortalCase, User

# Twelve bits: a few thousand hashes, solved here as the page's script solves them.
SMALL = dict(ACCOUNT_PUZZLE_BITS=12, ACCOUNT_PUZZLE_MAX_BITS=16)
JS_NEEDED = "short calculation"
STATIC = Path(__file__).resolve().parent.parent / "ultrastore_portal" / "static" / "portal"


@override_settings(**SMALL)
class DoorCase(PortalCase):
    def sign_up(self, name: str, puzzle: dict | None = None, nonce: str | None = None, **more):
        data = {"name": name.title(), "email": f"{name}@example.org", "password": PASSWORD, "password_again": PASSWORD}
        if puzzle:
            data.update(shield_challenge=puzzle["challenge"], shield_nonce=nonce or shield.solve(puzzle["challenge"], puzzle["bits"]))
        return self.client.post("/account/signup/", data, **more)

    def ask(self, door: str, email: str, **more) -> dict:
        answer = self.client.post("/account/shield/", {"door": door, "email": email}, **more)
        self.assertEqual(answer.status_code, 200)
        self.assertIn("no-cache", answer["Cache-Control"])
        return answer.json()

    def as_a_browser(self, name: str, **more):
        """What the page's script does: asks, solves when there is something to solve, sends."""
        puzzle = self.ask("signup", f"{name}@example.org", **more)
        return self.sign_up(name, puzzle if puzzle["bits"] else None, **more)


class SignUpTests(DoorCase):
    def test_a_household_s_requests_are_free_and_the_next_costs_a_puzzle(self):
        for name in ("ann", "ben", "cleo", "dan", "eve"):
            self.assertEqual(self.ask("signup", f"{name}@example.org"), {"bits": 0})
            self.assertContains(self.sign_up(name), "Check your mail")
        self.assertEqual((User.objects.filter(email__endswith="@example.org").count() - 1, len(mail.outbox)), (5, 5))
        # The sixth, from a browser without scripts: said, and nothing made or mailed.
        page = self.sign_up("finn")
        self.assertContains(page, JS_NEEDED)
        self.assertContains(page, "JavaScript")
        self.assertFalse(User.objects.filter(email="finn@example.org").exists())
        self.assertEqual(len(mail.outbox), 5)
        # From one with: asked, solved, sent.
        puzzle = self.ask("signup", "finn@example.org")
        self.assertEqual((puzzle["bits"], puzzle["algorithm"], puzzle["expires_in"]), (13, "sha256", 600))
        self.assertContains(self.sign_up("finn", puzzle), "Check your mail")
        self.assertTrue(User.objects.filter(email="finn@example.org", email_verified=False).exists())
        self.assertEqual(len(mail.outbox), 6)

    def test_a_puzzle_is_for_one_door_and_one_address_and_has_to_be_solved(self):
        for name in ("ann", "ben", "cleo", "dan", "eve"):
            self.sign_up(name)
        puzzle = self.ask("signup", "finn@example.org")
        wrong = next(str(n) for n in range(10_000) if shield.leading_zero_bits(shield.work(puzzle["challenge"], str(n))) < puzzle["bits"])
        self.assertContains(self.sign_up("finn", puzzle, wrong), JS_NEEDED)
        self.assertContains(self.sign_up("gina", puzzle), JS_NEEDED)                # Finn's, solved, for Gina
        reset = self.ask("reset", "finn@example.org")
        self.assertContains(self.sign_up("finn", reset), JS_NEEDED)                 # the other door's
        self.assertFalse(User.objects.filter(email__in=["finn@example.org", "gina@example.org"]).exists())
        self.assertContains(self.sign_up("finn", puzzle), "Check your mail")

    def test_the_price_rises_with_what_a_network_asks_for(self):
        bits = []
        for n in range(14):
            puzzle = self.ask("signup", f"p{n}@example.org")
            bits.append(puzzle["bits"])
            self.assertContains(self.sign_up(f"p{n}", puzzle if puzzle["bits"] else None), "Check your mail")
        self.assertEqual(bits, [0, 0, 0, 0, 0, 13, 14, 14, 15, 15, 15, 15, 16, 16])
        # Asking for puzzles and not using them does not keep them cheap: each one handed out counts.
        with self.settings(ACCOUNT_PUZZLE_MAX_BITS=24):
            asked = [self.ask("signup", f"q{n}@example.org")["bits"] for n in range(40)]
        self.assertEqual(asked, sorted(asked))
        self.assertEqual((asked[0], asked[-1]), (16, 18))
        # A network that has asked for nothing is handed none, however often it asks.
        self.assertEqual({self.ask("signup", f"r{n}@example.org", REMOTE_ADDR="203.0.113.9")["bits"] for n in range(12)}, {0})

    def test_another_network_is_another_asker(self):
        for n in range(5):
            self.sign_up(f"p{n}")
        self.assertContains(self.sign_up("here"), JS_NEEDED)
        self.assertContains(self.sign_up("elsewhere", REMOTE_ADDR="198.51.100.7"), "Check your mail")
        self.assertContains(self.sign_up("nextdoor", REMOTE_ADDR="198.51.100.200"), "Check your mail")    # the same /24
        self.assertEqual(Counted.objects.filter(what="door").exclude(key="").values("key").distinct().count(), 2)

    @override_settings(ACCOUNT_REQUESTS_MOST_PER_HOUR=7)
    def test_no_more_than_so_many_for_a_network_in_an_hour(self):
        answers = [self.as_a_browser(f"p{n}") for n in range(9)]
        self.assertEqual(["Check your mail" in a.content.decode() for a in answers], [True] * 7 + [False] * 2)
        self.assertContains(answers[8], "Too many requests came from this network")
        self.assertEqual(self.ask("signup", "late@example.org"), {"bits": 0})       # nothing to solve: it is refused
        # An hour later the network starts again.
        Counted.objects.update(at=timezone.now() - dt.timedelta(minutes=61))
        self.assertContains(self.sign_up("next"), "Check your mail")

    @override_settings(ACCOUNT_REQUESTS_FREE_PER_HOUR=1000, ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL=4)
    def test_a_flood_from_many_networks_makes_every_request_cost(self):
        for n in range(4):
            self.assertContains(self.sign_up(f"p{n}", REMOTE_ADDR=f"198.51.{n}.7"), "Check your mail")
        self.assertEqual(self.ask("signup", "fifth@example.org", REMOTE_ADDR="198.51.99.7")["bits"], 12)
        self.assertContains(self.sign_up("fifth", REMOTE_ADDR="198.51.99.7"), JS_NEEDED)

    def test_a_portal_may_ask_always_or_never(self):
        with self.settings(ACCOUNT_PUZZLE="always"):
            self.assertEqual(self.ask("signup", "first@example.org")["bits"], 12)
            self.assertContains(self.sign_up("first"), JS_NEEDED)
            self.assertContains(self.as_a_browser("first"), "Check your mail")
        with self.settings(ACCOUNT_PUZZLE="off"):
            for n in range(8):
                self.assertContains(self.sign_up(f"p{n}"), "Check your mail")

    def test_a_form_that_is_wrong_costs_nothing(self):
        for _ in range(20):
            self.assertContains(self.client.post("/account/signup/", {"name": "X", "email": "x@example.org", "password": "a", "password_again": "b"}),
                                "The two passwords differ")
        self.assertEqual(Counted.objects.count(), 0)
        for junk in ({"door": "signin", "email": "x@example.org"}, {"door": "signup", "email": "no address"}, {}):
            self.assertEqual(self.client.post("/account/shield/", junk).json(), {"bits": 0})
        self.assertEqual(self.client.get("/account/shield/").status_code, 405)
        self.assertEqual(Counted.objects.count(), 0)


class MailTests(DoorCase):
    def test_few_mails_go_to_one_address_in_a_day_whichever_door(self):
        User.objects.create_user("dana@example.org", PASSWORD, email_verified=True)
        with self.settings(ACCOUNT_PUZZLE="off"):
            self.sign_up("dana")                                                     # "you already have an account"
            for _ in range(2):
                self.client.post("/account/password/reset/", {"email": "dana@example.org"})
                self.client.post("/account/resend/", {"email": "Dana@Example.org"})  # (confirmed: no mail, counted all the same)
            self.assertEqual(len(mail.outbox), 3)
            # The sixth request for that address, at any door: refused, and it says no more than that.
            for page in (self.sign_up("dana"), self.client.post("/account/password/reset/", {"email": "dana@example.org"}),
                         self.client.post("/account/resend/", {"email": "dana@example.org"})):
                self.assertContains(page, "Enough mail went to this address today")
            self.assertEqual(len(mail.outbox), 3)
            # The same for an address that is nobody's: the answer does not tell.
            for _ in range(5):
                self.assertRedirects(self.client.post("/account/password/reset/", {"email": "nobody@example.org"}), "/account/password/reset/sent/")
            self.assertContains(self.client.post("/account/password/reset/", {"email": "nobody@example.org"}), "Enough mail went to this address today")
            # Somebody else's address is somebody else's.
            self.assertContains(self.sign_up("erin"), "Check your mail")
            # A day later it takes mail again.
            Counted.objects.update(at=timezone.now() - dt.timedelta(hours=25))
            self.client.post("/account/password/reset/", {"email": "dana@example.org"})
            self.assertEqual(len(mail.outbox), 5)

    def test_the_other_two_doors_ask_the_puzzle_too(self):
        User.objects.create_user("dana@example.org", PASSWORD, email_verified=True)
        User.objects.create_user("new@example.org", PASSWORD)
        for n in range(5):
            self.sign_up(f"p{n}")
        sent = len(mail.outbox)
        self.assertContains(self.client.post("/account/password/reset/", {"email": "dana@example.org"}), JS_NEEDED)
        self.assertContains(self.client.post("/account/resend/", {"email": "new@example.org"}), JS_NEEDED)
        self.assertEqual(len(mail.outbox), sent)
        for door, url, email in (("reset", "/account/password/reset/", "dana@example.org"), ("resend", "/account/resend/", "new@example.org")):
            puzzle = self.ask(door, email)
            self.assertGreaterEqual(puzzle["bits"], 13)
            answer = self.client.post(url, {"email": email, "shield_challenge": puzzle["challenge"],
                                            "shield_nonce": shield.solve(puzzle["challenge"], puzzle["bits"])})
            self.assertNotContains(answer, JS_NEEDED, status_code=answer.status_code)
        self.assertEqual(len(mail.outbox), sent + 2)

    def test_what_is_counted_names_nobody_and_goes_after_two_days(self):
        self.sign_up("ann", REMOTE_ADDR="203.0.113.9")
        rows = list(Counted.objects.values_list("what", "key"))
        self.assertEqual(sorted(what for what, _ in rows), ["door", "door", "mail"])
        for _, key in rows:
            self.assertNotIn("203.0.113", key)
            self.assertNotIn("ann@", key)
        Counted.objects.update(at=timezone.now() - dt.timedelta(days=3))
        self.assertEqual(shield.prune(), 3)


class PageTests(DoorCase):
    def test_the_three_pages_carry_the_script_and_say_which_door(self):
        for url, door in (("/account/signup/", "signup"), ("/account/resend/", "resend"), ("/account/password/reset/", "reset")):
            page = self.client.get(url)
            self.assertContains(page, f'data-shield="{door}"')
            self.assertContains(page, 'data-shield-url="/account/shield/"')
            self.assertContains(page, "portal/shield.js")
        self.assertNotContains(self.client.get("/account/signin/"), "data-shield")

    def test_the_page_s_script_finds_what_the_server_finds(self):
        """shield.js and accounts/shield.py were written apart, and so were
        ChatCube's relay and its app: one puzzle, one answer - 229, 34848."""
        challenge = "UltraShield test challenge.v1"
        self.assertEqual((shield.solve(challenge, 8), shield.solve(challenge, 16)), ("229", "34848"))
        script = f'const S = require({str(STATIC / "shield.js")!r}); console.log(S.solveNow({challenge!r}, 8), S.solveNow({challenge!r}, 16), S.sha256Hex("abc"));'
        try:
            said = subprocess.run(["node", "-e", script], capture_output=True, text=True, timeout=60)
        except FileNotFoundError:
            self.skipTest("no node to run the page's script with")
        self.assertEqual(said.stdout.split(), ["229", "34848", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"], said.stderr)


class PuzzleTests(DoorCase):
    def test_only_this_portal_s_puzzle_for_this_subject_in_time(self):
        puzzle = shield.puzzle("signup:ann@example.org", 10)
        nonce = shield.solve(puzzle["challenge"], 10)
        self.assertTrue(shield.solved(puzzle["challenge"], nonce, "signup:ann@example.org"))
        self.assertTrue(shield.solved(puzzle["challenge"], nonce, "signup:ann@example.org"))      # every worker, as often as shown
        self.assertFalse(shield.solved(puzzle["challenge"], nonce, "signup:ben@example.org"))
        for no_number in ("", "12a", "-1", "1" * 21, " 5"):
            self.assertFalse(shield.solved(puzzle["challenge"], no_number, "signup:ann@example.org"))
        payload, mac = puzzle["challenge"].split(".")
        for forged in ("", "x", payload + ".", "." + mac, payload[:-2] + "AA." + mac):
            self.assertFalse(shield.solved(forged, nonce, "signup:ann@example.org"))
        with self.settings(SECRET_KEY="another portal's"):
            self.assertFalse(shield.solved(puzzle["challenge"], nonce, "signup:ann@example.org"))
        with override_settings():
            import time
            real = time.time
            try:
                time.time = lambda: real() + 601
                self.assertFalse(shield.solved(puzzle["challenge"], nonce, "signup:ann@example.org"))
            finally:
                time.time = real

    def test_a_network_is_a_household(self):
        self.assertEqual(shield.network_of("203.0.113.7"), "203.0.113.0/24")
        self.assertEqual(shield.network_of("2001:db8:1:2ff::1"), "2001:db8:1:200::/56")
        self.assertEqual(shield.network_of("::ffff:203.0.113.7"), "203.0.113.0/24")
        self.assertEqual(shield.network_of(""), "")
