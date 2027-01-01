"""Help: a question to the team as a conversation, from an application and
from the help page - who reads it, what an older application sees of it,
what waits for whom, and what is left when its time is over (the acceptance
rules 6 to 10 of Docs/Research/UltraAdminDesignProposal.md)."""

from __future__ import annotations

import datetime as dt
import re

from django.contrib.auth import get_user_model
from django.core import mail
from django.core.cache import cache
from django.test import Client, override_settings
from django.urls import reverse
from django.utils import timezone

from ultrastore_portal import waiting
from ultrastore_portal.accounts import closure, shield
from ultrastore_portal.feedback import conversations, services
from ultrastore_portal.feedback.constants import SEED_HELP_REPLIES, SEED_REPLIES, SUPPORT, mail_texts, texts_of
from ultrastore_portal.feedback.models import Attachment, Entry, Help, Item, Reply

from .test_feedback import Service

User = get_user_model()
PASSWORD = "a long enough password"


class HelpCase(Service):
    """Anna asks, Ben is somebody else; Sam is support, Mo a moderator, Fin the finance, Ada the auditor."""

    def setUp(self):
        super().setUp()
        cache.clear()
        self.team = {name: User.objects.create_user(f"{name}@team.example", PASSWORD, name=name.title(), email_verified=True, is_staff=True, operator_roles=[role])
                     for name, role in (("sam", "support"), ("mo", "moderator"), ("fin", "finance"), ("ada", "auditor"))}
        self.sam, self.mo, self.ada = (self.operator(self.team[name], PASSWORD) for name in ("sam", "mo", "ada"))

    def ask(self, who: dict | None = None, **over) -> dict:
        return self.new_item(who, **{"kind": "support", "product": "", "title": "My licence does not arrive", "body": "I paid yesterday.", **over})

    def one(self, item: dict) -> Item:
        return Item.objects.get(pk=item["id"])

    def waits(self) -> list[int]:
        return [row.item_id for row in conversations.waiting()]


class ApplicationTests(HelpCase):
    def test_a_question_is_its_persons_and_the_teams(self):
        item = self.ask(private=False)
        self.assertEqual((item["kind"], item["status"], item["private"], item["votes"]), ("support", "new", True, 0), "private whatever the form said")
        self.assertEqual(item["help"]["about"], {"kind": "", "id": "", "title": ""})
        self.assertEqual(self.get(f"/v1/items/{item['id']}", self.anna).json()["body"], "I paid yesterday.")
        # Nobody else finds it: not by its number, on the board, in a search, or as something like a new title.
        for who in ({}, self.ben):
            self.assertEqual(self.get(f"/v1/items/{item['id']}", who).status_code, 404)
            for query in ({}, {"kind": "support"}, {"q": "licence"}, {"help": "1"}):
                self.assertEqual(self.get("/v1/items", who, **query).json()["items"], [], query)
            self.assertEqual(self.get("/v1/items/similar", who, title="My licence does not arrive").json()["items"], [])
            self.assertFalse(any(self.get("/v1/roadmap", who).json().values()))
            self.assertIn(self.post(f"/v1/items/{item['id']}/comments", {"body": "Me too"}, who).status_code, (401, 404))
        self.refused(self.put(f"/v1/items/{item['id']}/vote", who=self.anna), 400, "no_votes")
        self.assertEqual(self.get(f"/v1/admin/items/{item['id']}", self.sam).json()["help"]["trust"], "account")

    def test_an_application_from_before_hears_of_it_only_when_it_asks(self):
        self.new_item(title="Dark mode, please")
        item = self.ask()
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Look at it now."}, self.sam)
        older, newer = self.get("/v1/me/items", self.anna).json(), self.get("/v1/me/items", self.anna, help="1").json()
        self.assertEqual(([i["kind"] for i in older["items"]], older["total"], older["unread"]), (["feature"], 1, 0))
        self.assertEqual((sorted(i["kind"] for i in newer["items"]), newer["total"], newer["unread"]), (["feature", "support"], 2, 1))
        self.assertEqual([k["kind"] for k in self.get("/v1/kinds", help="1").json()["kinds"]][-1], "support")
        self.assertEqual((self.get("/v1/admin/items", self.sam).json()["total"], self.get("/v1/admin/items", self.sam, help="1").json()["total"]), (1, 2))
        self.assertEqual(self.get("/v1/admin/items", self.sam, kind="support").json()["total"], 1)
        self.assertNotIn("support", self.get("/v1/admin/stats", self.sam).json()["by_kind"])
        self.assertEqual(self.get("/v1/admin/stats", self.sam, help="1").json()["by_kind"]["support"], 1)
        self.assertNotIn("help-solved", [r["id"] for r in self.get("/v1/admin/replies", self.sam).json()["replies"]])
        self.assertIn("help-solved", [r["id"] for r in self.get("/v1/admin/replies", self.sam, help="1").json()["replies"]])

    def test_who_waits_for_whom(self):
        item = self.ask()
        self.assertEqual(self.waits(), [item["id"]])
        group = next(g for g in waiting.describe(self.team["sam"])["groups"] if g["kind"] == "help")
        self.assertEqual((group["count"], group["yours"], group["items"][0]["target"]), (1, True, {"kind": "conversation", "id": str(item["id"])}))
        self.assertNotIn("help", [g["kind"] for g in waiting.describe(self.team["fin"])["groups"]])
        # A note for the team answers nobody; the answer does.
        path = f"/v1/admin/items/{item['id']}/comments"
        self.post(path, {"body": "Looks like the webhook.", "internal": True}, self.sam)
        self.assertEqual(self.waits(), [item["id"]])
        self.post(path, {"body": "Which address did you pay with?", "status": "clarifying"}, self.sam)
        self.assertEqual(self.waits(), [])
        shown = self.get(f"/v1/items/{item['id']}", self.anna).json()
        self.assertTrue(shown["help"]["waiting_for_you"])
        self.assertEqual([e["body"] for e in shown["entries"]], ["Which address did you pay with?", "clarifying"], "and not the note")
        # Her answer: in progress again, and it waits for the team.
        self.post(f"/v1/items/{item['id']}/comments", {"body": "With this one."}, self.anna)
        self.assertEqual((self.one(item).status, self.waits()), ("in_progress", [item["id"]]))
        self.post(path, {"body": "There it is.", "status": "solved"}, self.sam)
        self.assertEqual(self.waits(), [])
        self.assertIsNotNone(self.one(item).help.solved_at)

    def test_whoever_was_answered_does_not_read_new(self):
        item = self.ask()
        path = f"/v1/admin/items/{item['id']}/comments"
        self.post(path, {"body": "For us.", "internal": True}, self.sam)
        self.assertEqual(self.one(item).status, "new")
        self.post(path, {"body": "We look into it."}, self.sam)
        self.assertEqual((self.one(item).status, self.waits()), ("in_progress", []))
        # What the team set is the team's: an answer changes no other status.
        self.put(f"/v1/admin/items/{item['id']}", {"status": "solved"}, self.sam)
        self.post(path, {"body": "One more thing."}, self.sam)
        self.assertEqual(self.one(item).status, "solved")

    def test_a_solved_one_opens_again_for_thirty_days(self):
        item = self.ask()
        self.put(f"/v1/admin/items/{item['id']}", {"status": "solved"}, self.sam)
        self.assertEqual(self.post(f"/v1/items/{item['id']}/comments", {"body": "It is gone again."}, self.anna).status_code, 200)
        self.assertEqual((self.one(item).status, self.one(item).help.solved_at, self.waits()), ("new", None, [item["id"]]))
        self.put(f"/v1/admin/items/{item['id']}", {"status": "solved"}, self.sam)
        Help.objects.update(solved_at=timezone.now() - dt.timedelta(days=31))
        self.refused(self.post(f"/v1/items/{item['id']}/comments", {"body": "And again."}, self.anna), 409, "solved_long_ago")
        self.assertEqual(self.one(item).status, "solved")
        after = self.ask(title="It is gone again", continues=item["id"])
        self.assertEqual(after["help"]["continues"], item["id"])
        self.refused(self.post("/v1/items", {"kind": "support", "title": "Not mine", "body": "x", "continues": item["id"]}, self.ben), 404, "no_such_item")

    def test_what_it_is_about_is_the_persons_own(self):
        self.assertEqual(self.ask(about="storage")["help"]["about"], {"kind": "storage", "id": "", "title": ""})
        self.refused(self.post("/v1/items", {"kind": "support", "title": "My order", "body": "x", "about": "order:nothing"}, self.anna), 404, "no_such_thing")
        self.refused(self.post("/v1/items", {"kind": "support", "title": "My order", "body": "x", "about": "weather"}, self.anna), 400, "bad_about")
        self.refused(self.post("/v1/items", {"kind": "support", "title": "My order", "body": "x", "about": "decision:release:1"}, self.anna), 404, "no_such_thing")
        self.refused(self.post("/v1/items", {"kind": "support", "title": "No words", "body": ""}, self.anna), 400, "bad_request")

    def test_an_operator_reads_what_it_is_about_only_where_their_roles_open(self):
        order = bought(self.anna_account)
        item = self.ask(about=f"order:{order.public_id}")
        self.assertIn(order.app_name, item["help"]["about"]["title"])
        seen = self.get(f"/v1/admin/items/{item['id']}", self.sam).json()["help"]
        self.assertEqual((seen["closed"], seen["about"]["id"]), (False, order.public_id))
        for answer in (self.get(f"/v1/admin/items/{item['id']}", self.mo), self.get("/v1/admin/items", self.mo, help="1")):
            self.assertNotIn(order.public_id, answer.content.decode(), "a moderator does not open orders")
            self.assertNotIn(order.app_name, answer.content.decode())
        self.assertTrue(self.get(f"/v1/admin/items/{item['id']}", self.mo).json()["help"]["closed"])
        # Somebody else's order reads like none.
        self.refused(self.post("/v1/items", {"kind": "support", "title": "My order", "body": "x", "about": f"order:{order.public_id}"}, self.ben), 404, "no_such_thing")

    def test_it_never_becomes_anything_else(self):
        item, error = self.ask(), self.new_item(kind="error", product="app.texter", title="Crash on save")
        self.refused(self.put(f"/v1/admin/items/{item['id']}", {"kind": "error", "product": "app.texter"}, self.sam), 400, "bad_kind")
        self.refused(self.put(f"/v1/admin/items/{error['id']}", {"kind": "support"}, self.sam), 400, "bad_kind")
        self.put(f"/v1/admin/items/{item['id']}", {"private": False}, self.sam)
        self.assertTrue(self.one(item).private)
        mine = self.new_item(kind="error", product="app.texter", title="Crash on save, privately", private=True)
        self.refused(self.post(f"/v1/admin/items/{item['id']}/merge", {"into": mine["id"]}, self.sam), 400, "bad_merge")
        self.refused(self.post(f"/v1/admin/items/{mine['id']}/merge", {"into": item["id"]}, self.sam), 400, "bad_merge")
        self.refused(self.post(f"/v1/admin/items/{item['id']}/forward", {"to": "x@example.org"}, self.sam), 400, "not_forwarded")

    def test_two_of_the_team_at_one_conversation(self):
        item = self.ask()
        path = f"/v1/admin/items/{item['id']}"
        self.assertEqual(self.post(path + "/open", who=self.sam).json(), {"opened": {}})
        self.assertEqual(self.post(path + "/open", who=self.mo).json()["opened"]["name"], "Sam")
        self.assertEqual(self.get(path, self.mo).json()["help"]["opened"]["name"], "Sam")
        self.assertEqual(self.get(path, self.sam).json()["help"]["opened"], {})
        Help.objects.update(opened_at=timezone.now() - dt.timedelta(minutes=6))
        self.assertEqual(self.post(path + "/open", who=self.mo).json(), {"opened": {}})
        # Sam answers; Mo, who has not read it, is told instead of answering as well.
        said = self.post(path + "/comments", {"body": "Here it is.", "after": 0}, self.sam).json()
        self.refused(self.post(path + "/comments", {"body": "Here it is, too.", "after": 0}, self.mo), 409, "answered_meanwhile")
        self.assertEqual(self.post(path + "/comments", {"body": "Anything else?", "after": said["id"]}, self.mo).status_code, 200)
        self.assertEqual(self.post(path + "/comments", {"body": "A note", "internal": True, "after": 0}, self.sam).status_code, 200)
        self.assertEqual(Entry.objects.filter(item_id=item["id"], kind="comment").count(), 2)

    def test_the_answer_by_mail(self):
        item = self.ask(language="de")
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "A note: nobody's.", "internal": True}, self.sam)
        self.assertEqual(mail.outbox, [])
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Schauen Sie jetzt."}, self.sam)
        self.assertEqual((len(mail.outbox), mail.outbox[0].to), (1, ["anna@example.org"]))
        self.assertIn("hat Ihre Frage", mail.outbox[0].body)
        self.assertIn(f"/help/{self.one(item).help.public_id}/", mail.outbox[0].body)
        self.assertNotIn("secret", mail.outbox[0].body, "an account signs in")
        self.put("/v1/me/settings", {"mail": False}, self.anna)
        self.post(f"/v1/admin/items/{item['id']}/comments", {"body": "Und?"}, self.sam)
        self.assertEqual(len(mail.outbox), 1, "she turned the mails off")

    def test_the_team_writes_first(self):
        given = {"account": self.anna_account.pk, "title": "Your cloud storage is stopped", "body": "We stopped it, because…", "about": "storage"}
        for who in (self.mo, self.ada):
            self.refused(self.post("/v1/admin/conversations", given, who), 403, "forbidden")
        self.put("/v1/me/settings", {"mail": False}, self.anna)
        made = self.post("/v1/admin/conversations", given, self.sam).json()
        self.assertEqual((made["status"], made["help"]["channel"], self.waits()), ("clarifying", "team", []))
        self.assertEqual(mail.outbox[-1].to, ["anna@example.org"], "the first words are always mailed")
        mine = self.get("/v1/me/items", self.anna, help="1").json()
        self.assertEqual((mine["items"][0]["id"], mine["unread"]), (made["id"], 1))
        self.assertEqual(self.get(f"/v1/items/{made['id']}", self.anna).json()["entries"][0]["author_name"], "Sam")
        self.refused(self.post("/v1/admin/conversations", {**given, "account": 99999}, self.sam), 404, "no_such_account")
        self.refused(self.post("/v1/admin/conversations", {**given, "about": "order:whatever"}, self.sam), 404, "no_such_thing")


class AnswersTests(HelpCase):
    def fitting(self, q: str, language: str = "") -> list[dict]:
        return self.post("/v1/help/answers", {"q": q, "language": language}).json()["answers"]

    def test_answers_that_fit_are_shown_first(self):
        found = self.fitting(q="I have forgotten my password")
        self.assertEqual(found[0]["id"], "help-password")
        found = self.fitting(q="Ich habe mein Passwort vergessen", language="de-AT")
        self.assertEqual(found[0]["id"], "help-password")
        self.assertIn("neues Passwort", found[0]["text"])
        for language, question, fits in (("ja", "パスワードを忘れました", "help-password"), ("zh-Hans", "我的云存储满了", "help-storage"), ("th", "ลืมรหัสผ่าน", "help-password"),
                                         ("fr", "Comment mettre fin à mon abonnement ?", "help-subscription"), ("ru", "Потерял телефон с кодами", "help-two-factor")):
            self.assertEqual(self.fitting(q=question, language=language)[0]["id"], fits, language)
        self.assertEqual(self.fitting(q="xyzzy"), [])
        self.assertEqual(self.fitting(q=""), [])
        # One that is not for Help is no answer to a question, whatever its mark says.
        for kinds, offered in (([], []), (["error"], []), (["error", "support"], ["xyzzy"])):
            services.put_reply("xyzzy", title="Xyzzy", body="Xyzzy is the word.", status="", kinds=kinds, position=1, texts={}, shown=True)
            self.assertEqual([a["id"] for a in self.fitting(q="xyzzy")], offered, kinds)
        # Only what the team marked: never the other standard replies.
        for question in ("thanks for your feedback entry", "we are looking into it and will answer you here"):
            self.assertTrue({a["id"] for a in self.fitting(q=question)} <= {r["id"] for r in SEED_HELP_REPLIES if r.get("shown")})

    def test_the_team_marks_one(self):
        given = {"title": "Opening hours", "body": "We answer from Monday to Friday.", "kinds": ["support"], "status": "solved"}
        self.assertFalse(self.put("/v1/admin/replies/hours", given, self.sam).json()["shown"])
        self.assertEqual(self.fitting(q="On which monday do you answer?"), [])
        self.assertTrue(self.put("/v1/admin/replies/hours", {**given, "shown": True}, self.sam).json()["shown"])
        self.assertEqual(self.fitting(q="On which monday do you answer?")[0]["id"], "hours")
        self.assertTrue(self.put("/v1/admin/replies/hours", given, self.sam).json()["shown"], "left out, it stays as it was")
        self.refused(self.put("/v1/admin/replies/hours", {**given, "shown": True, "body": "Dear {name}, no."}, self.sam), 400, "bad_text")

    def test_every_language_has_them(self):
        languages = set(mail_texts())
        for reply in (*SEED_REPLIES, *SEED_HELP_REPLIES):
            texts = texts_of(reply["id"])
            self.assertEqual(set(texts) | {"en"}, languages, reply["id"])
            self.assertTrue(all(text.strip() for text in texts.values()))
        for language, words in mail_texts().items():
            self.assertTrue({"help_intro", "help_began", "help_outro"} <= set(words), language)
            self.assertTrue("{title}" in words["help_intro"] and "{title}" in words["help_began"], language)
        self.assertEqual(Reply.objects.filter(shown=True).count(), sum(1 for r in SEED_HELP_REPLIES if r.get("shown")))


@override_settings(ACCOUNT_PUZZLE="off")
class PageTests(HelpCase):
    def link_for(self, email: str, browser=None, about: str = "") -> str:
        with self.captureOnCommitCallbacks(execute=True):
            answer = (browser or Client()).post("/help/" + (f"?about={about}" if about else ""), {"email": email})
        self.assertContains(answer, "Look at your mail")
        return re.search(r"/help/write/\S+", mail.outbox[-1].body).group()

    def write(self, link: str, **over) -> str:
        """The conversation's address after the question was sent."""
        with self.captureOnCommitCallbacks(execute=True):
            answer = Client().post(link, {"title": "I cannot sign in", "body": "My phone is gone.", "about": "account", **over})
        self.assertEqual(answer.status_code, 302, answer.content[:2000])
        return answer["Location"].replace("http://testserver", "")

    def test_somebody_who_cannot_sign_in(self):
        link = self.link_for("Anna@Example.org")
        self.assertEqual(mail.outbox[-1].to, ["anna@example.org"])
        self.assertFalse(Help.objects.exists(), "nothing is kept before they write")
        self.assertContains(Client().get(link), "You read <b>anna@example.org</b>")
        self.assertFalse(Help.objects.exists(), "a mail server that opens the link writes nothing")
        page = self.write(link)
        row = Help.objects.get()
        self.assertEqual((row.item.author, row.email, row.channel, conversations.trust(row)), (None, "anna@example.org", "page", "address"))
        self.assertIn("secret=", page)
        answer = Client().get(page)
        self.assertContains(answer, "My phone is gone.")
        self.assertEqual(answer["Referrer-Policy"], "no-referrer")
        for wrong in (page.split("?")[0] + "?secret=nonsense", page.split("?")[0] + "?secret="):
            self.assertIn(Client().get(wrong).status_code, (302, 404))
        # The account with this address does not get it: nobody signed in wrote it.
        browser = Client()
        browser.force_login(self.anna_account)
        self.assertEqual(browser.get(page.split("?")[0]).status_code, 404)
        self.assertEqual(self.get("/v1/me/items", self.anna, help="1").json()["total"], 0)
        # The team reads that an address is proved, and - who opens people - which.
        seen = self.get(f"/v1/admin/items/{row.item_id}", self.sam).json()
        self.assertEqual((seen["help"]["trust"], seen["help"]["email"], seen["author_name"]), ("address", "anna@example.org", "Guest"))
        self.assertEqual(self.get(f"/v1/admin/items/{row.item_id}", self.mo).json()["help"]["email"], "")
        # The answer goes to the address, with the way back.
        self.post(f"/v1/admin/items/{row.item_id}/comments", {"body": "We can take it off."}, self.sam)
        self.assertEqual(mail.outbox[-1].to, ["anna@example.org"])
        self.assertIn(page, mail.outbox[-1].body)
        with self.captureOnCommitCallbacks(execute=True):
            self.assertEqual(Client().post(page, {"body": "Please do."}).status_code, 302)
        self.assertContains(Client().get(page), "Please do.")
        self.assertEqual(self.waits(), [row.item_id])
        self.assertContains(Client().get(link), "I cannot sign in", msg_prefix="and the link leads back to it")

    def test_a_buyer_without_an_account_picks_the_order_of_that_address(self):
        order = bought(None)
        link = self.link_for("guest@example.org", about=f"order:{order.public_id}")
        self.assertContains(Client().get(link), f'<option value="order:{order.public_id}" selected>')
        self.write(link, title="No licence", about=f"order:{order.public_id}")
        row = Help.objects.get()
        self.assertEqual((row.about_kind, row.about_ref), ("order", order.public_id))
        # Another address finds neither the order nor a word about it.
        other = self.link_for("eve@example.org", about=f"order:{order.public_id}")
        self.assertNotContains(Client().get(other), order.public_id)
        self.assertContains(Client().post(other, {"title": "No licence", "body": "x", "about": f"order:{order.public_id}"}), "Select a valid choice")

    def test_a_decision_is_about_the_persons_own(self):
        from ultrastore_portal.store.models import Publisher, PublisherMember
        publisher = Publisher.objects.create(slug="anna-apps", name="Anna Apps", support_email="anna@example.org", state=Publisher.SUSPENDED)
        PublisherMember.objects.create(publisher=publisher, user=self.anna_account, role=PublisherMember.OWNER)
        for who, offered in ((self.anna_account, True), (self.ben_account, False)):
            browser = Client()
            browser.force_login(who)
            page = browser.get("/help/?about=decision:publisher:anna-apps").content.decode()
            self.assertEqual(("The decision on Anna Apps" in page, 'value="decision" selected' in page), (offered, not offered), who.email)

    def test_the_page_does_not_tell_who_has_an_account(self):
        answers = []
        for email in ("anna@example.org", "nobody@example.org"):
            answers.append(Client().post("/help/", {"email": email}).content.decode().replace(email, "X"))
        strip = lambda page: re.sub(r'name="csrfmiddlewaretoken" value="[^"]*"', "", page)   # noqa: E731
        self.assertEqual(strip(answers[0]), strip(answers[1]))
        self.assertEqual([m.body.count("\n") for m in mail.outbox[:1]], [m.body.count("\n") for m in mail.outbox[1:]])

    def test_the_doors_limits_hold(self):
        with override_settings(ACCOUNT_MAILS_PER_ADDRESS_PER_DAY=2):
            for _ in range(2):
                self.link_for("nobody@example.org")
            self.assertContains(Client().post("/help/", {"email": "nobody@example.org"}), "Enough mail went to this address")
        with override_settings(ACCOUNT_PUZZLE="always", ACCOUNT_PUZZLE_BITS=4, ACCOUNT_PUZZLE_MAX_BITS=8):
            browser = Client()
            self.assertContains(browser.post("/help/", {"email": "eve@example.org"}), "short calculation")
            asked = browser.post(reverse("account:shield"), {"door": "help", "email": "eve@example.org"}).json()
            solved = {"shield_challenge": asked["challenge"], "shield_nonce": shield.solve(asked["challenge"], asked["bits"])}
            self.assertContains(browser.post("/help/", {"email": "eve@example.org", **solved}), "Look at your mail")
        link = self.link_for("many@example.org")
        for _ in range(conversations.PER_ADDRESS_A_DAY):
            self.write(link)
        self.assertContains(Client().post(link, {"title": "One more", "body": "x", "about": ""}), "a lot for one day")

    def test_a_link_is_good_for_a_day_and_for_its_address(self):
        link = self.link_for("anna@example.org")
        self.assertEqual(Client().get(link[:-4] + "abc/").status_code, 404)
        from unittest import mock
        with mock.patch("django.core.signing.time.time", return_value=timezone.now().timestamp() + 25 * 3600):
            self.assertContains(Client().get(link), "not good any more", status_code=404)

    def test_signed_in_one_writes_at_once_and_picks_what_it_is_about(self):
        order = bought(self.anna_account)
        browser = Client()
        browser.force_login(self.anna_account)
        page = browser.get(f"/help/?about=order:{order.public_id}")
        self.assertContains(page, f'<option value="order:{order.public_id}" selected>')
        answer = browser.post("/help/", {"title": "No licence", "body": "Nothing came.", "about": f"order:{order.public_id}"})
        row = Help.objects.get()
        self.assertRedirects(answer, f"/help/{row.public_id}/")
        self.assertEqual((row.item.author, row.about_ref, conversations.trust(row)), (self.anna_account, order.public_id, "account"))
        self.assertContains(browser.get("/help/"), "No licence")
        other = Client()
        other.force_login(self.ben_account)
        self.assertEqual(other.get(f"/help/{row.public_id}/").status_code, 404)
        self.assertEqual(Client().get(f"/help/{row.public_id}/").status_code, 302, "to the sign-in")
        # What is not hers is not on the list, so the form does not take it.
        self.assertContains(other.post("/help/", {"title": "No licence", "body": "x", "about": f"order:{order.public_id}"}), "Select a valid choice")
        # Notes stay with the team here as well.
        services.add_entry(row.item, kind=Entry.NOTE, author_name="Sam", staff=True, body="She is right.")
        self.assertNotContains(browser.get(f"/help/{row.public_id}/"), "She is right.")


class KeepingTests(HelpCase):
    def test_what_was_solved_long_ago_is_emptied(self):
        old, fresh, still_open = self.ask(title="An old question", about="storage"), self.ask(title="A newer one"), self.ask(title="An open one")
        self.assertEqual(self.upload(old["id"], "shot.png", b"old bytes", self.anna).status_code, 200)
        self.assertEqual(self.upload(fresh["id"], "same.png", b"old bytes", self.anna).status_code, 200)
        self.assertEqual(self.upload(old["id"], "only.png", b"only here", self.anna).status_code, 200)
        self.post(f"/v1/admin/items/{old['id']}/comments", {"body": "Dear Anna, done.", "status": "solved"}, self.sam)
        self.put(f"/v1/admin/items/{fresh['id']}", {"status": "solved"}, self.sam)
        Help.objects.filter(item_id=old["id"]).update(solved_at=timezone.now() - dt.timedelta(days=731))
        paths = {a.name: services.attachment_path(a.sha256) for a in Attachment.objects.all()}
        with self.captureOnCommitCallbacks(execute=True):
            self.assertEqual(conversations.maintain(), 1)
        self.assertEqual(conversations.maintain(), 0)
        row = self.one(old)
        self.assertEqual((row.title, row.body, row.author, row.author_name, row.status, row.kind), ("(no longer kept)", "", None, services.FORMER_NAME, "solved", SUPPORT))
        self.assertEqual((row.help.about_kind, row.help.about_ref, row.help.secret, [e.kind for e in row.entries.all()]), ("storage", "", "", ["status"]))
        self.assertEqual((paths["only.png"].exists(), paths["same.png"].exists()), (False, True), "bytes another item carries stay")
        self.assertEqual([self.one(i).title for i in (fresh, still_open)], ["A newer one", "An open one"])

    def test_an_erased_account_leaves_no_words_to_the_team(self):
        item, error = self.ask(), self.new_item(kind="error", product="app.texter", title="Crash on save")
        closure.erase(self.anna_account)
        self.assertEqual((self.one(item).body, self.one(item).title), ("", "(no longer kept)"))
        self.assertEqual(self.one(error).title, "Crash on save")
        self.assertEqual(conversations.trust(Help.objects.get()), "nothing")


def bought(user):
    """An order of this account's, paid."""
    from decimal import Decimal

    from ultrastore_portal.billing.models import Order
    from ultrastore_portal.store.models import App, Publisher

    publisher, _ = Publisher.objects.get_or_create(slug="nord", defaults={"name": "Nord", "support_email": "nord@example.org", "state": Publisher.APPROVED})
    app, _ = App.objects.get_or_create(app_id="org.nord.paint", defaults={"publisher": publisher, "name": "Nord Paint"})
    return Order.objects.create(app=app, app_name="Nord Paint", amount=Decimal("19.00"), list_price=Decimal("19.00"), currency="EUR", provider="skrill", status=Order.PAID,
                                buyer=user, payer_email=user.email if user else "guest@example.org", paid_at=timezone.now(), receipt_no=Order.objects.count() + 1)
