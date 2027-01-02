"""The support mailboxes (feedback/mailboxes.py): what becomes of a mail,
what it does not prove, how it is answered, and the reading of a mailbox -
against an IMAP server of a few lines, with the library that reads a real one."""

from __future__ import annotations

import datetime as dt
import re
import socketserver
import threading
from email.message import EmailMessage
from io import StringIO
from unittest import mock

from django.contrib.auth import get_user_model
from django.core import mail as outbox
from django.core.exceptions import ImproperlyConfigured
from django.core.management import call_command
from django.db import OperationalError
from django.test import SimpleTestCase, override_settings
from django.utils import timezone

from ultrastore_portal import waiting
from ultrastore_portal.feedback import conversations, mailboxes
from ultrastore_portal.feedback.constants import mail_texts
from ultrastore_portal.feedback.models import Entry, Help, Item, Mail, Mailbox
from ultrastore_portal.settings import mailbox_from_url

from .test_help import HelpCase

User = get_user_model()
BOXES = {name: {"address": f"{name}@team.example", "host": "127.0.0.1", "port": 1, "tls": "no", "user": name, "password": "right", "folder": "INBOX"} for name in ("support", "abuse")}
PICTURE = b"\x89PNG\r\n\x1a\n" + b"x" * 20000


def letter(text: str = "My licence does not arrive.", *, sender: str = "Anna <anna@people.example>", subject: str = "Licence", message_id: str = "<1@people.example>", page: str = "",
           files: tuple = (), **headers) -> bytes:
    message = EmailMessage()
    message["From"], message["To"], message["Subject"] = sender, "support@team.example", subject
    if message_id:
        message["Message-ID"] = message_id
    message.set_content(text)
    for name, value in headers.items():     # after the text, which takes the "Content-" ones for its own
        message[name.replace("_", "-")] = value
    if page:
        message.add_alternative(page, subtype="html")
    for name, kind, data in files:
        message.add_attachment(data, maintype=kind.split("/")[0], subtype=kind.split("/")[1], filename=name)
    return message.as_bytes()


@override_settings(MAILBOXES=BOXES, DEFAULT_FROM_EMAIL="UltraStore <noreply@team.example>", SUPPORT_EMAIL="support@team.example")
class MailCase(HelpCase):
    def setUp(self):
        super().setUp()
        outbox.outbox.clear()

    def take(self, *args, box: str = "support", **more) -> Item | None:
        """One mail; the conversation it is in now."""
        raw = args[0] if args and isinstance(args[0], bytes) else letter(*args, **more)
        before = set(Mail.objects.values_list("pk", flat=True))
        self.became = mailboxes.take(box, raw)
        new = Mail.objects.exclude(pk__in=before).select_related("item__help").first()
        return new.item if new else None

    def answer(self, item: Item, said: str = "We are looking.", who: dict | None = None):
        return self.post(f"/v1/admin/items/{item.pk}/comments", {"body": said}, who or self.sam)

    def notes(self, item: Item) -> str:
        return "\n".join(item.entries.filter(kind=Entry.NOTE).values_list("body", flat=True))


class TakingTests(MailCase):
    def test_a_mail_is_a_conversation_that_waits_for_the_team(self):
        item = self.take(Content_Language="de-DE")
        self.assertEqual((self.became, item.title, item.body, item.private, item.language, item.author), ("new", "Licence", "My licence does not arrive.", True, "de-DE", None))
        self.assertEqual((item.help.channel, item.help.mailbox, item.help.email), ("mail", "support", "anna@people.example"))
        self.assertEqual(self.waits(), [item.pk])
        shown = self.get(f"/v1/admin/items/{item.pk}", self.sam).json()["help"]
        self.assertEqual((shown["channel"], shown["mailbox"], shown["trust"], shown["email"]), ("mail", "support", "nothing", "anna@people.example"))

    def test_an_address_in_a_mail_proves_nothing(self):
        # Anna has an account with just this address.
        anna = User.objects.get(pk=self.ask_account())
        item = self.take(sender=anna.email)
        self.assertEqual(conversations.trust(item.help), "nothing")
        Help.objects.filter(item=item).update(confirmed_at=timezone.now())      # not even then
        self.assertEqual(conversations.trust(Help.objects.get(item=item)), "nothing")
        refused = self.client.post("/v1/support/people/open", {"account": "", "from": {"kind": "conversation", "id": item.pk}}, content_type="application/json", headers=self.sam)
        self.refused(refused, 403, "nobody_known")
        # It is in none of her lists, on no page of hers, and takes none of her questions of the day.
        self.assertEqual(conversations.of_address(anna.email), [])
        self.assertEqual(conversations.begun_today(anna.email), 0)
        self.assertIsNone(conversations.by_secret(item.help.public_id, item.help.secret))

    def ask_account(self) -> int:
        return Item.objects.get(pk=self.ask()["id"]).author_id

    def test_the_team_lists_each_mailbox_for_itself(self):
        one, two = self.take(), self.take(box="abuse", message_id="<2@x>")
        by_app = self.ask()["id"]
        listed = lambda **query: {row["id"] for row in self.get("/v1/admin/items", self.sam, help="1", **query).json()["items"]}   # noqa: E731
        self.assertEqual((listed(mailbox="support"), listed(mailbox="abuse"), listed(mailbox="dsa"), listed()), ({one.pk}, {two.pk}, set(), {one.pk, two.pk, by_app}))
        self.assertEqual([(box["name"], box["address"], box["trouble"]) for box in self.get("/v1/admin/me", self.sam).json()["mailboxes"]],
                         [("support", "support@team.example", ""), ("abuse", "abuse@team.example", "")])

    def test_what_is_left_in_the_mailbox(self):
        for why, over in (("automatic", {"Auto_Submitted": "auto-replied"}), ("automatic", {"X_Autoreply": "yes"}), ("bulk", {"List_Unsubscribe": "<mailto:x@x>"}), ("bulk", {"Precedence": "bulk"}),
                          ("spam", {"X_Spam_Flag": "YES"}), ("ours", {"sender": "support@team.example"}), ("ours", {"sender": "UltraStore <NOREPLY@team.example>"}),
                          ("no sender", {"sender": "nobody"}), ("no sender", {"sender": "\"a b\"@"})):
            self.assertIsNone(self.take(**over), over)
            self.assertEqual(self.became, why, over)
        self.assertFalse(Item.objects.filter(kind="support").exists())
        # What a system reports to abuse@ carries such headers, and is what the mailbox is for.
        self.assertIsNotNone(self.take(box="abuse", Precedence="bulk", Auto_Submitted="auto-generated", List_Id="<reports.example>"))

    def test_a_report_of_abuse_written_by_a_program(self):
        raw = (b"From: reports@isp.example\r\nTo: abuse@team.example\r\nSubject: abuse report\r\nMessage-ID: <r1@isp.example>\r\nMIME-Version: 1.0\r\nAuto-Submitted: auto-generated\r\n"
               b'Content-Type: multipart/report; report-type=feedback-report; boundary="b"\r\n\r\n--b\r\nContent-Type: text/plain\r\n\r\nThis is a report.\r\n--b\r\n'
               b"Content-Type: message/feedback-report\r\n\r\nFeedback-Type: abuse\r\nVersion: 1\r\n\r\n--b\r\nContent-Type: message/rfc822\r\nContent-Disposition: inline\r\n\r\n"
               b"From: a@team.example\r\nSubject: buy\r\n\r\nBuy this.\r\n--b--\r\n")
        item = self.take(raw, box="abuse")
        self.assertEqual((item.body, sorted(item.attachments.values_list("name", flat=True))), ("This is a report.", ["message.eml", "message.txt"]))

    def test_a_mail_is_taken_once(self):
        first = self.take()
        self.assertIsNone(self.take(box="abuse"))
        self.assertEqual((self.became, Item.objects.filter(kind="support").count()), ("twice", 1))
        # Without a number of its own it is known by what it says.
        self.assertIsNotNone(self.take(message_id=""))
        self.assertIsNone(self.take(message_id=""))
        self.assertEqual(self.became, "twice")
        self.assertEqual(first.mails.count(), 1)

    def test_answers_go_where_the_mail_wants_them_and_the_team_reads_it(self):
        item = self.take(sender="Anna <anna@people.example>", Reply_To="Ben <ben@elsewhere.example>")
        self.assertEqual(item.help.email, "ben@elsewhere.example")
        self.assertIn("anna@people.example", self.notes(item))
        # Never to ourselves.
        self.assertEqual(self.take(Reply_To="support@team.example", message_id="<3@x>").help.email, "anna@people.example")

    def test_a_name_that_reads_like_an_address_is_a_name(self):
        self.assertEqual(self.take(sender="=?utf-8?q?victim=40people=2Eexample_=3Cvictim=40people=2Eexample=3E=2C?= <other@people.example>").help.email, "other@people.example")

    def test_the_files_come_along_as_many_as_an_item_has_room_for(self):
        files = (("../../licence.pdf", "application/pdf", b"%PDF"), ("big.bin", "application/octet-stream", b"1" * (1024 * 1024 + 1)), *((f"{n}.png", "image/png", PICTURE) for n in range(4)))
        with override_settings(FEEDBACK_MAX_ATTACHMENTS=3, FEEDBACK_MAX_ATTACHMENT_MB=1):
            item = self.take(files=files)
        self.assertEqual(list(item.attachments.order_by("pk").values_list("name", "media_type")), [("licence.pdf", "application/pdf"), ("0.png", "image/png"), ("1.png", "image/png")])
        self.assertIn("big.bin, 2.png, 3.png", self.notes(item))
        got = self.get(f"/v1/items/{item.pk}/attachments/{item.attachments.first().pk}", self.sam)
        self.assertEqual(b"".join(got.streaming_content), b"%PDF")

    def test_a_page_is_read_as_words_and_a_link_says_where_it_goes(self):
        raw = (b'From: anna@people.example\r\nSubject: =?utf-8?b?w4RyZ2Vy?=\r\nMessage-ID: <5@x>\r\nContent-Type: text/html; charset="utf-8"\r\n\r\n'
               b'<html><head><title>T</title><style>p {}</style></head><body><p>Hello &amp; good day,</p><p>look <a href="https://evil.example/x">at the store</a><br>Anna</p>'
               b"<script>alert(1)</script></body></html>")
        item = self.take(raw)
        self.assertEqual((item.title, item.body), ("Ärger", "Hello & good day,\n\nlook at the store (https://evil.example/x)\nAnna"))
        self.assertEqual(self.take("The plain one", page="<p>The page</p>", message_id="<6@x>").body, "The plain one")

    def test_what_is_badly_written_is_read_all_the_same(self):
        raw = (b"From: anna@people.example\r\nSubject: a\x00b\xff c\r\nMessage-ID: no id at all\r\nDate: never\r\nContent-Type: text/plain; charset=punycode\r\n\r\nW\xc3\xa4r\x00e \xff?\r\n")
        item = self.take(raw)
        self.assertNotIn("\0", item.title + item.body)
        self.assertIn("Wäre", item.body)
        self.assertEqual(self.take(b"From: anna@people.example\r\n\r\n").title, "(no subject)")

    def test_a_long_text_is_cut_and_says_so(self):
        item = self.take("word " * 10000)
        self.assertEqual(len(item.body), 20000)
        self.assertIn("longer", self.notes(item))

    def test_a_flood_from_one_address(self):
        items = [self.take(message_id=f"<{n}@x>", subject=f"Nr. {n}") for n in range(8)]
        self.assertEqual(len({item.pk for item in items}), 5, "five conversations a day, and then the last one goes on")
        self.assertIn("Nr. 7", items[-1].entries.last().body)
        with mock.patch.object(mailboxes, "A_SENDER_A_DAY", 8):
            self.assertIsNone(self.take(message_id="<9@x>"))
            self.assertEqual(self.became, "too many")
            self.assertIsNotNone(self.take(message_id="<10@x>", sender="ben@people.example"))


class AnswerTests(MailCase):
    def test_from_mail_to_mail_and_back(self):
        item = self.take()
        self.assertEqual(self.answer(item).status_code, 200)
        sent, = outbox.outbox
        self.assertEqual((sent.from_email, sent.to, sent.subject), ("ULTRA OS <support@team.example>", ["anna@people.example"], "Re: Licence"))
        self.assertTrue(sent.body.startswith("We are looking.\n"))
        self.assertIn("/help/", sent.body)
        self.assertNotIn(item.help.secret, sent.body)
        self.assertEqual((sent.extra_headers["In-Reply-To"], self.waits()), ("<1@people.example>", []))
        # Her mail program quotes it, and she writes above.
        again = self.take("Thank you, it is here!\n\nOn Sat, 2 Jan 2027, ULTRA OS\n<support@team.example> wrote:\n> We are looking.\n>\n> -- \n", subject="Re: Licence", message_id="<2@people.example>",
                          In_Reply_To=sent.extra_headers["Message-ID"])
        self.assertEqual((again.pk, self.became, again.entries.last().body, self.waits()), (item.pk, "joined", "Thank you, it is here!", [item.pk]))
        self.answer(item, "Good.")
        self.assertEqual(outbox.outbox[1].extra_headers["References"].split()[0], "<1@people.example>")
        self.assertEqual(outbox.outbox[1].extra_headers["In-Reply-To"], "<2@people.example>")
        self.assertEqual(outbox.outbox[1].message()["Message-ID"], outbox.outbox[1].extra_headers["Message-ID"])

    def test_only_the_address_of_a_conversation_goes_on_with_it(self):
        item = self.take()
        other = self.take("I was copied in.", sender="ben@people.example", message_id="<2@x>", References="<1@people.example>")
        self.assertNotEqual(other.pk, item.pk)
        self.assertIn(f"conversation {item.pk}", self.notes(other))
        # Nor does a mail go into a conversation that did not come by mail.
        asked = Item.objects.get(pk=self.ask()["id"])
        Mail.objects.create(item=asked, key=mailboxes._key("<app@x>"), message_id="<app@x>", sent=True)
        self.assertNotEqual(self.take(message_id="<3@x>", In_Reply_To="<app@x>").pk, asked.pk)

    def test_a_solved_one_opens_again_and_later_is_a_new_one(self):
        item = self.take()
        self.post(f"/v1/admin/items/{item.pk}/comments", {"body": "Done.", "status": "solved"}, self.sam)
        self.take("It is not.", message_id="<2@x>", In_Reply_To="<1@people.example>")
        self.assertEqual((self.became, Item.objects.get(pk=item.pk).status), ("joined", "new"))
        Item.objects.filter(pk=item.pk).update(status="solved")
        Help.objects.filter(item=item).update(solved_at=timezone.now() - dt.timedelta(days=31))
        later = self.take("Me again.", message_id="<3@x>", In_Reply_To="<1@people.example>")
        self.assertEqual((self.became, later.help.continues_id), ("new", item.pk))

    def test_an_answer_that_comes_back_waits_again(self):
        item = self.take()
        self.answer(item)
        report = lambda of, action="failed": (      # noqa: E731
            'From: MAILER-DAEMON@mx.example\r\nTo: support@team.example\r\nSubject: Undelivered\r\nAuto-Submitted: auto-replied\r\nMIME-Version: 1.0\r\n'
            'Content-Type: multipart/report; report-type=delivery-status; boundary="b"\r\n\r\n--b\r\nContent-Type: text/plain\r\n\r\nSorry.\r\n--b\r\nContent-Type: message/delivery-status\r\n\r\n'
            f'Reporting-MTA: dns; mx.example\r\n\r\nFinal-Recipient: rfc822; anna@people.example\r\nAction: {action}\r\nStatus: 5.1.1\r\nDiagnostic-Code: smtp; 550 No such user\r\n\r\n--b\r\n'
            f'Content-Type: message/rfc822\r\n\r\nMessage-ID: {of}\r\nSubject: Re: Licence\r\n\r\nWe are looking.\r\n--b--\r\n').encode()
        own = outbox.outbox[0].extra_headers["Message-ID"]
        self.assertIsNone(self.take(report(own, "delayed")))
        self.assertEqual((self.became, self.waits()), ("automatic", []))
        self.assertIsNone(self.take(report("<1@people.example>")))      # one of hers, not of ours
        self.assertEqual(self.became, "automatic")
        self.take(report(own))
        self.assertEqual((self.became, self.waits()), ("returned", [item.pk]))
        self.assertIn("550 No such user", self.notes(item))

    def test_a_mail_server_that_takes_nothing_is_said(self):
        item = self.take()
        with mock.patch("ultrastore_portal.feedback.mail.EmailMessage.send", side_effect=OSError), self.assertLogs("ultrastore_portal.feedback.mail", "WARNING"):
            self.assertEqual(self.answer(item).status_code, 200)
        self.assertEqual(self.waits(), [item.pk])
        self.assertIn("not sent", self.notes(item))
        with override_settings(EMAIL_BACKEND="django.core.mail.backends.console.EmailBackend"):
            self.refused(self.answer(item), 503, "no_mail")

    def test_the_closing_words_are_there_in_every_language(self):
        self.assertEqual([code for code, words in mail_texts().items() if not words.get("help_mail_outro", "").strip()], [])
        item = self.take(Content_Language="de")
        self.answer(item)
        self.assertIn(mail_texts()["de"]["help_mail_outro"], outbox.outbox[0].body)

    def test_what_is_emptied_keeps_no_address_and_no_number(self):
        item = self.take(files=(("a.pdf", "application/pdf", b"%PDF"),))
        conversations.empty(item.help)
        row = Help.objects.get(item=item)
        self.assertEqual((row.email, row.mailbox, item.mails.count(), item.attachments.count()), ("", "support", 0, 0))
        self.assertNotEqual(self.take("Hello?", message_id="<2@x>", In_Reply_To="<1@people.example>").pk, item.pk)


class WordsTests(SimpleTestCase):
    def test_own_words(self):
        for text, own in (("Yes.\n\n> Do you?", "Yes."), ("Yes.", "Yes."), ("> Do you?\nYes.\n> And now?\nNo.", "> Do you?\nYes.\n> And now?\nNo."), ("> only\n> this", "> only\n> this"),
                          ("My answer:\n> quoted", "My answer:"), ("Yes.\n\nAm 2.1.2027 schrieb ULTRA OS:\n\n> x", "Yes."), ("See 3 things:\n\n\n> x", "See 3 things:\n\n\n> x")):
            self.assertEqual(mailboxes.own_words(text), own, text)

    def test_the_address_of_a_mailbox(self):
        box = mailbox_from_url("abuse", "imaps://abuse%40ultraos.eu:p%2Fw@imap.example.org/Support/Abuse")
        self.assertEqual(box, {"address": "abuse@ultraos.eu", "host": "imap.example.org", "port": 993, "tls": "always", "user": "abuse@ultraos.eu", "password": "p/w", "folder": "Support/Abuse"})
        self.assertEqual(mailbox_from_url("dsa", "imap://team:pw@imap.example.org?address=DSA@ultraos.eu")["tls"], "start")
        self.assertEqual(mailbox_from_url("dsa", "imap://team:pw@127.0.0.1:1143?address=dsa@ultraos.eu")["tls"], "no")
        for bad in ("imaps://host", "https://a%40b.c:pw@host", "imaps://team:pw@host", "imaps://a%40b.c@host", "imaps://a%40b.c:pw@host/K%C3%A4se", "imaps://a%40b.c:pw@host/a%0d%0ab"):
            with self.assertRaises(ImproperlyConfigured, msg=bad):
                mailbox_from_url("support", bad)


class Imap(socketserver.ThreadingTCPServer):
    """As much of an IMAP server as is spoken to here."""
    allow_reuse_address = daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), ImapTalk)
        self.mails: dict[int, bytes] = {}
        self.seen: set[int] = set()
        self.asked: list[str] = []
        self.validity, self.sizes = 7, {}


class ImapTalk(socketserver.StreamRequestHandler):
    def say(self, *lines: bytes) -> None:
        self.wfile.write(b"".join(line + b"\r\n" for line in lines))

    def handle(self) -> None:
        server: Imap = self.server
        self.say(b"* OK hello")
        while line := self.rfile.readline().strip().decode():
            tag, _, rest = line.partition(" ")
            server.asked.append(rest)
            word = rest.split(" ")[0].upper()
            ok = f"{tag} OK done".encode()
            if word == "CAPABILITY":
                self.say(b"* CAPABILITY IMAP4rev1", ok)
            elif word == "LOGIN":
                self.say(ok if '"right"' in rest else f"{tag} NO wrong".encode())
            elif word == "SELECT":
                self.say(f"* {len(server.mails)} EXISTS".encode(), f"* OK [UIDVALIDITY {server.validity}] .".encode(), ok)
            elif rest.upper().startswith("UID SEARCH"):
                first = re.search(r"UID (\d+):\*", rest[10:])
                found = [uid for uid in server.mails if not first or uid >= int(first.group(1))] or sorted(server.mails)[-1:]     # as the standard has it: the last one always
                self.say(b"* SEARCH " + " ".join(map(str, found)).encode(), ok)
            elif rest.upper().startswith("UID FETCH"):
                uid = int(rest.split(" ")[2])
                if uid in server.mails and "RFC822.SIZE" in rest:
                    self.say(f"* 1 FETCH (UID {uid} RFC822.SIZE {server.sizes.get(uid, len(server.mails[uid]))})".encode())
                elif uid in server.mails:
                    some = re.search(r"<0\.(\d+)>", rest)
                    raw = server.mails[uid][:int(some.group(1))] if some else server.mails[uid]
                    self.wfile.write(f"* 1 FETCH (UID {uid} BODY[] {{{len(raw)}}}\r\n".encode() + raw + b")\r\n")
                self.say(ok)
            elif rest.upper().startswith("UID STORE"):
                server.seen.add(int(rest.split(" ")[2]))
                self.say(ok)
            elif word == "LOGOUT":
                self.say(b"* BYE", ok)
                return
            else:
                self.say(f"{tag} BAD what".encode())


class ReadingTests(MailCase):
    def setUp(self):
        super().setUp()
        self.server = Imap()
        threading.Thread(target=self.server.serve_forever, kwargs={"poll_interval": 0.02}, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        boxes = {"support": {**BOXES["support"], "port": self.server.server_address[1]}}
        changed = override_settings(MAILBOXES=boxes)
        changed.enable()
        self.addCleanup(changed.disable)

    def run_it(self, code: int = 0) -> str:
        out = StringIO()
        try:
            call_command("feedback", "mail", stdout=out)
            self.assertEqual(code, 0)
        except SystemExit as ended:
            self.assertEqual(ended.code, code)
        return out.getvalue()

    def titles(self) -> list[str]:
        return list(Item.objects.filter(kind="support").order_by("pk").values_list("title", flat=True))

    def test_what_is_new_is_taken_once_and_marked(self):
        self.server.mails = {3: letter(subject="Old")}
        self.assertIn("1 there before", self.run_it())
        self.assertEqual(self.run_it(), "support: nothing new\n")
        self.server.mails |= {4: letter(subject="One", message_id="<4@x>"), 5: letter(subject="News", message_id="<5@x>", List_Id="<news>"), 9: letter(subject="Two", message_id="<9@x>")}
        self.assertEqual(self.run_it(), "support: 2 new, 1 bulk\n")
        self.assertEqual((self.titles(), self.server.seen), (["One", "Two"], {4, 9}))
        self.assertEqual(self.run_it(), "support: nothing new\n")
        box = Mailbox.objects.get()
        self.assertEqual((box.last_uid, box.trouble, box.read_at is not None), (9, "", True))
        self.assertFalse([line for line in self.server.asked if "DELETE" in line.upper() or "EXPUNGE" in line.upper()])

    def test_one_that_nobody_can_read_does_not_keep_the_next(self):
        self.run_it()
        self.server.mails = {1: letter(subject="Bad"), 2: letter(subject="Good", message_id="<2@x>")}
        read = mailboxes.read_letter
        with mock.patch.object(mailboxes, "read_letter", side_effect=lambda raw, box: read(raw, box) if b"Good" in raw else 1 / 0), self.assertLogs("ultrastore_portal.feedback.mailboxes", "WARNING"):
            self.assertEqual(self.run_it(1), "support: 1 unreadable, 1 new\n")
        self.assertEqual((self.titles(), self.server.seen), (["Good"], {2}))

    def test_what_is_not_the_mails_fault_is_tried_again(self):
        self.run_it()
        self.server.mails = {1: letter(subject="One")}
        with mock.patch.object(mailboxes, "take", side_effect=OperationalError), self.assertRaises(OperationalError):
            mailboxes.read_all()
        with mock.patch.object(mailboxes, "take", side_effect=OSError("disk full")):
            self.assertIn("cannot be reached or broke off", self.run_it(1))
        self.assertEqual(self.run_it(), "support: 1 new\n")
        self.assertEqual(Mailbox.objects.get().trouble, "")

    def test_a_mailbox_that_does_not_open_is_told(self):
        self.run_it()
        with override_settings(MAILBOXES={"support": {**BOXES["support"], "port": self.server.server_address[1], "password": "wrong"}, "abuse": {**BOXES["abuse"], "port": 1}}):
            said = self.run_it(1)
            self.assertIn("support: The mailbox does not accept the name and the password", said)
            self.assertIn("abuse: The mail server cannot be reached", said)
            self.assertIn("password", self.get("/v1/admin/me", self.sam).json()["mailboxes"][0]["trouble"])
            # The team is told where it reads what waits, once it is no matter of a minute.
            self.assertEqual([notice["text"] for notice in waiting.notices(self.team["sam"])], ["The mailbox abuse@team.example could not be read for more than an hour: The mail server cannot be reached or broke off (ConnectionRefusedError)."])
            Mailbox.objects.filter(name="support").update(read_at=timezone.now() - dt.timedelta(hours=2))
            self.assertEqual(len(waiting.notices(self.team["sam"])), 2)
            self.assertEqual(waiting.notices(self.team["fin"]), [])
        with override_settings(MAILBOXES={}):
            self.assertIn("no mailbox is set up", self.run_it())

    def test_a_large_one_comes_without_its_files(self):
        self.run_it()
        raw = letter("See the film.", files=(("film.mp4", "video/mp4", b"1" * 400000),))
        self.server.mails, self.server.sizes = {1: raw}, {1: mailboxes.WHOLE_BYTES + 1}
        self.run_it()
        item = Item.objects.get(kind="support")
        self.assertEqual((item.body, item.attachments.count()), ("See the film.", 0))
        self.assertIn("film.mp4", self.notes(item))

    def test_when_the_server_counts_anew_nothing_comes_twice(self):
        self.run_it()
        self.server.mails = {5: letter(subject="One")}
        self.run_it()
        self.server.validity, self.server.mails = 8, {1: letter(subject="One"), 2: letter(subject="Two", message_id="<2@x>")}
        self.assertEqual(self.run_it(), "support: 1 twice, 1 new\n")
        self.assertTrue(any(re.search(r"SEARCH SINCE \d\d-[A-Z][a-z]{2}-\d{4}$", line) for line in self.server.asked), self.server.asked)
        self.assertEqual((self.titles(), Mailbox.objects.get().last_uid), (["One", "Two"], 2))

    def test_a_flood_ends_for_the_day_and_says_so(self):
        self.run_it()
        self.server.mails = {n: letter(subject=f"Nr. {n}", sender=f"a{n}@x.example", message_id=f"<{n}@x>") for n in range(1, 6)}
        with mock.patch.object(mailboxes, "A_DAY", 3):
            self.assertIn("rest waits until tomorrow", self.run_it(1))
            self.assertEqual(len(self.titles()), 3)
        with mock.patch.object(mailboxes, "A_RUN", 1):
            self.assertEqual(self.run_it(), "support: 1 new\n")
        self.run_it()
        self.assertEqual(len(self.titles()), 5)
