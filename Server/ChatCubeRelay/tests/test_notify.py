"""The senders: what goes to BudgetSMS, to an SMS webhook, to Twilio and to an
SMTP server."""

from __future__ import annotations

import base64
import io
import json
import logging
import smtplib
import threading
import urllib.error
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, HTTPServer

import pytest

from chatcube_relay.config import Settings
from chatcube_relay.notify import Notifier, mask_email, mask_phone


def test_nothing_configured_sends_nothing():
    n = Notifier(Settings())
    assert not n.can_email and not n.can_sms
    assert not n.send_email("a@example.org", "s", "t") and not n.send_sms("+15550001", "t")


def test_sms_webhook_posts_json_with_its_token():
    received = {}

    class Handler(BaseHTTPRequestHandler):
        def do_POST(self):
            received["body"] = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            received["auth"] = self.headers.get("Authorization")
            self.send_response(204)
            self.end_headers()

        def log_message(self, *args):
            pass

    server = HTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.handle_request, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_address[1]}/sms"
    n = Notifier(Settings(sms="webhook", sms_webhook_url=url, sms_webhook_token="t0ken"))
    assert n.can_sms and n.send_sms("+4915123456789", "code 123456")
    server.server_close()
    assert received["body"] == {"to": "+4915123456789", "text": "code 123456"}
    assert received["auth"] == "Bearer t0ken"


def test_twilio_gets_its_form_and_basic_auth(monkeypatch):
    seen = {}

    class Response:
        status = 201

        def __enter__(self):
            return self

        def __exit__(self, *args):
            return False

    def fake_urlopen(request, timeout=0):
        seen["url"] = request.full_url
        seen["auth"] = request.get_header("Authorization")
        seen["form"] = urllib.parse.parse_qs(request.data.decode())
        return Response()

    monkeypatch.setattr(urllib.request, "urlopen", fake_urlopen)
    n = Notifier(Settings(sms="twilio", twilio_account_sid="AC123", twilio_auth_token="secret",
                          twilio_from="+15550000000"))
    assert n.can_sms and n.send_sms("+4915123456789", "code 123456")
    assert seen["url"] == "https://api.twilio.com/2010-04-01/Accounts/AC123/Messages.json"
    assert seen["auth"] == "Basic " + base64.b64encode(b"AC123:secret").decode()
    assert seen["form"] == {"To": ["+4915123456789"], "From": ["+15550000000"], "Body": ["code 123456"]}


BUDGETSMS = dict(sms="budgetsms", budgetsms_username="ultraosdev", budgetsms_userid="123456", budgetsms_handle="s3cret")


def budgetsms_answers(monkeypatch, answer):
    """BudgetSMS stands in: every request is noted and gets `answer`, an
    HTTP 200 with that text, or an exception raised."""
    asked = []

    def fake_urlopen(url, timeout=0):
        asked.append(url)
        if isinstance(answer, Exception):
            raise answer
        return io.BytesIO(answer)

    monkeypatch.setattr(urllib.request, "urlopen", fake_urlopen)
    return asked


def test_budgetsms_gets_the_account_the_sender_and_the_number_without_its_plus(monkeypatch, caplog):
    asked = budgetsms_answers(monkeypatch, b"OK 25487134\n")
    n = Notifier(Settings(**BUDGETSMS))
    with caplog.at_level(logging.INFO):
        assert n.can_sms and n.send_sms("+4915123456789", "code 123456 & more")
    url = urllib.parse.urlsplit(asked[0])
    assert (url.scheme, url.netloc, url.path) == ("https", "api.budgetsms.net", "/sendsms/")
    assert urllib.parse.parse_qs(url.query) == {
        "username": ["ultraosdev"], "userid": ["123456"], "handle": ["s3cret"], "from": ["ChatCube"],
        "to": ["4915123456789"], "msg": ["code 123456 & more"]}
    assert "25487134" in caplog.text                            # what BudgetSMS asks for when an SMS did not arrive


@pytest.mark.parametrize("answer, reason", [
    (b"ERR 1001", "not enough credit"),
    (b"ERR 1004", "IP address"),
    (b"ERR 2010", "2010"),
    (b"<html>maintenance</html>", "neither OK nor ERR"),
    (b"", "neither OK nor ERR"),
    (urllib.error.URLError("connection refused"), "connection refused"),
])
def test_an_sms_budgetsms_did_not_take_is_not_sent_though_it_answers_200(monkeypatch, caplog, answer, reason):
    asked = budgetsms_answers(monkeypatch, answer)
    assert not Notifier(Settings(**BUDGETSMS)).send_sms("+4915123456789", "code 123456")
    assert len(asked) == 1 and reason in caplog.text
    for private in ("4915123456789", "123456", "s3cret"):       # the number, the code, the account
        assert private not in caplog.text


@pytest.mark.parametrize("wrong", [
    {"budgetsms_username": ""}, {"budgetsms_userid": ""}, {"budgetsms_handle": ""},
    {"budgetsms_from": "TwelveLetter"}, {"budgetsms_from": "Chat Cube"}, {"budgetsms_from": "1" * 17}])
def test_budgetsms_set_up_wrongly_offers_no_sms_and_says_so(caplog, wrong):
    n = Notifier(Settings(**{**BUDGETSMS, **wrong}))
    assert not n.can_sms and not n.send_sms("+4915123456789", "code 123456")
    assert "CHATCUBE_RELAY_BUDGETSMS_USERNAME" in caplog.text


def test_budgetsms_is_set_up_from_the_environment(monkeypatch):
    for name, value in {"SMS": "BudgetSMS", "BUDGETSMS_USERNAME": "ultraosdev", "BUDGETSMS_USERID": "123456",
                        "BUDGETSMS_HANDLE": " s3cret ", "BUDGETSMS_FROM": ""}.items():
        monkeypatch.setenv("CHATCUBE_RELAY_" + name, value)
    s = Settings.from_environment()
    assert (s.sms, s.budgetsms_username, s.budgetsms_userid, s.budgetsms_handle) == ("budgetsms", "ultraosdev", "123456", "s3cret")
    assert s.budgetsms_from == "ChatCube" and Notifier(s).can_sms
    monkeypatch.setenv("CHATCUBE_RELAY_BUDGETSMS_FROM", "ULTRAOS")
    assert Settings.from_environment().budgetsms_from == "ULTRAOS"


def test_smtp_starttls_login_and_message(monkeypatch):
    calls = []

    class FakeSMTP:
        def __init__(self, host, port, timeout=0):
            calls.append(("connect", host, port))

        def __enter__(self):
            return self

        def __exit__(self, *args):
            return False

        def starttls(self, context=None):
            calls.append(("starttls",))

        def login(self, user, password):
            calls.append(("login", user, password))

        def send_message(self, message):
            calls.append(("send", message["From"], message["To"], message["Subject"], message.get_content()))

    monkeypatch.setattr(smtplib, "SMTP", FakeSMTP)
    n = Notifier(Settings(smtp_host="mail.example.org", smtp_from="ChatCube <no-reply@example.org>",
                          smtp_user="relay", smtp_password="pw"))
    assert n.can_email and n.send_email("erin@example.org", "Your code", "123456")
    assert calls[0] == ("connect", "mail.example.org", 587)
    assert ("starttls",) in calls and ("login", "relay", "pw") in calls
    assert calls[-1][:4] == ("send", "ChatCube <no-reply@example.org>", "erin@example.org", "Your code")
    assert calls[-1][4].strip() == "123456"


def test_a_failing_server_is_a_false_not_an_exception(monkeypatch):
    def refuse(*args, **kwargs):
        raise OSError("connection refused")

    monkeypatch.setattr(smtplib, "SMTP", refuse)
    assert not Notifier(Settings(smtp_host="mail.example.org", smtp_from="x@example.org")).send_email("a@b.c", "s", "t")


class RefusingSMTP:
    """A server that ends the session with an error - and, by the subject,
    does not take the message in the first place."""

    def __init__(self, host, port, timeout=0):
        pass

    def __enter__(self):
        return self

    def __exit__(self, kind, *args):
        if kind is None:
            raise smtplib.SMTPResponseException(421, b"closing")

    def starttls(self, context=None):
        pass

    def send_message(self, message):
        if message["Subject"] == "refused":
            raise smtplib.SMTPRecipientsRefused({message["To"]: (550, b"no such mailbox")})


def test_an_address_the_server_refuses_is_a_false_and_not_in_the_log(monkeypatch, caplog):
    monkeypatch.setattr(smtplib, "SMTP", RefusingSMTP)
    n = Notifier(Settings(smtp_host="mail.example.org", smtp_from="x@example.org"))
    assert not n.send_email("erin@example.org", "refused", "t")
    assert "no such mailbox" in caplog.text and "e***@example.org" in caplog.text
    assert "erin@example.org" not in caplog.text


def test_a_message_the_server_took_is_sent_however_the_session_ends(monkeypatch, caplog):
    monkeypatch.setattr(smtplib, "SMTP", RefusingSMTP)
    assert Notifier(Settings(smtp_host="mail.example.org", smtp_from="x@example.org")).send_email("a@b.c", "s", "t")
    assert not caplog.text


@pytest.mark.parametrize("address", ["a@[.c", ":;@b.c", "erin@example.org\nBcc: all@example.org"])
def test_an_address_no_header_takes_is_a_false_too(address):
    # (The first two pass the relay's own check of an address.)
    n = Notifier(Settings(smtp_host="mail.example.org", smtp_from="x@example.org"))
    assert not n.send_email(address, "s", "t")


def test_an_outbox_that_cannot_be_written_is_a_false_too(tmp_path):
    n = Notifier(Settings(outbox=str(tmp_path)))
    assert not n.send_sms("+4915123456789", "t") and not n.send_email("erin@example.org", "s", "t")


def test_a_webhook_that_is_no_address_is_a_false_too():
    assert not Notifier(Settings(sms="webhook", sms_webhook_url="gateway")).send_sms("+4915123456789", "t")


def test_masks():
    assert mask_email("erin@example.org") == "e***@example.org"
    assert mask_phone("+49 151 2345 6789") == "+49 ••• 89"
