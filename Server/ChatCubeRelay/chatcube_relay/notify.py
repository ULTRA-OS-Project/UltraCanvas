"""Sending the codes: e-mail through an SMTP server, SMS through BudgetSMS,
Twilio or a generic HTTP webhook - or, for development and the tests, into an
outbox file (one JSON object per line) instead of either.

What is configured decides what the relay offers: a channel with no sender
gets no codes, and account recovery needs both (see app.py)."""

from __future__ import annotations

import base64
import http.client
import json
import logging
import re
import smtplib
import ssl
import threading
import time
import urllib.parse
import urllib.request
from email.message import EmailMessage

from .config import Settings

log = logging.getLogger("chatcube_relay.notify")

# An SMS is waited for by the owner who asked for its code (app.py,
# SEND_WAIT_SECONDS): a gateway that does not answer has failed by then.
SMS_TIMEOUT_SECONDS = 15
BUDGETSMS_URL = "https://api.budgetsms.net/sendsms/"
# The errors whoever runs the relay can do something about; the others are
# in chapter 11 of BudgetSMS' "HTTP API Specification".
BUDGETSMS_ERRORS = {
    "1001": "the account has not enough credit",
    "1002": "wrong username, userid or handle",
    "1003": "the account is not active",
    "1004": "the account does not allow this server's IP address",
}


class Notifier:
    """Sends a text to an e-mail address or a phone number. Blocking: the
    app calls it on a worker thread - before it answers for a link or a code
    that confirms, to say whether that went out, and after it for the rest."""

    def __init__(self, settings: Settings) -> None:
        self.settings = settings
        self._outbox_lock = threading.Lock()
        if settings.sms == "budgetsms" and not self.can_sms:
            log.warning("no SMS: CHATCUBE_RELAY_SMS is budgetsms, which needs CHATCUBE_RELAY_BUDGETSMS_USERNAME, "
                        "_USERID and _HANDLE, and as _FROM up to 11 letters and digits or up to 16 digits")

    # ---- what is available ---------------------------------------------------

    @property
    def can_email(self) -> bool:
        s = self.settings
        return bool(s.outbox) or bool(s.smtp_host and s.smtp_from)

    @property
    def can_sms(self) -> bool:
        s = self.settings
        if s.outbox:
            return True
        if s.sms == "budgetsms":
            return bool(s.budgetsms_username and s.budgetsms_userid and s.budgetsms_handle
                        and re.fullmatch(r"[A-Za-z0-9]{1,11}|[0-9]{1,16}", s.budgetsms_from))
        if s.sms == "twilio":
            return bool(s.twilio_account_sid and s.twilio_auth_token and s.twilio_from)
        if s.sms == "webhook":
            return bool(s.sms_webhook_url)
        return False

    # ---- sending ----------------------------------------------------------------

    def send_email(self, to: str, subject: str, text: str) -> bool:
        if self.settings.outbox:
            return self._to_outbox({"channel": "email", "to": to, "subject": subject, "text": text})
        if not self.can_email:
            return False
        s = self.settings
        sent = False
        try:
            message = EmailMessage()
            message["From"] = s.smtp_from
            message["To"] = to
            message["Subject"] = subject
            message.set_content(text)
            if s.smtp_security == "ssl":
                with smtplib.SMTP_SSL(s.smtp_host, s.smtp_port, context=ssl.create_default_context(),
                                      timeout=30) as smtp:
                    self._login_and_send(smtp, message)
                    sent = True
            else:
                with smtplib.SMTP(s.smtp_host, s.smtp_port, timeout=30) as smtp:
                    if s.smtp_security == "starttls":
                        smtp.starttls(context=ssl.create_default_context())
                    self._login_and_send(smtp, message)
                    sent = True
        except Exception as error:
            # (Any: Python's e-mail headers fail on an address like "a@[.c"
            # with whatever they stumble over, an AttributeError.) A server that took the message and then ended the session badly
            # has it all the same.
            if not sent:
                # Never the code or the address in full: the log is not private
                # (and a server that refuses the address names it).
                log.warning("e-mail to %s not sent: %s", mask_email(to), str(error).replace(to, mask_email(to)))
        return sent

    def _login_and_send(self, smtp: smtplib.SMTP, message: EmailMessage) -> None:
        if self.settings.smtp_user:
            smtp.login(self.settings.smtp_user, self.settings.smtp_password)
        smtp.send_message(message)

    def send_sms(self, to: str, text: str) -> bool:
        if self.settings.outbox:
            return self._to_outbox({"channel": "phone", "to": to, "text": text})
        if not self.can_sms:
            return False
        s = self.settings
        if s.sms == "budgetsms":
            return self._send_budgetsms(to, text)
        try:
            if s.sms == "twilio":
                url = f"https://api.twilio.com/2010-04-01/Accounts/{urllib.parse.quote(s.twilio_account_sid)}/Messages.json"
                body = urllib.parse.urlencode({"To": to, "From": s.twilio_from, "Body": text}).encode()
                request = urllib.request.Request(url, data=body, method="POST")
                credentials = f"{s.twilio_account_sid}:{s.twilio_auth_token}".encode()
                request.add_header("Authorization", "Basic " + base64.b64encode(credentials).decode())
                request.add_header("Content-Type", "application/x-www-form-urlencoded")
            else:
                body = json.dumps({"to": to, "text": text}).encode()
                request = urllib.request.Request(s.sms_webhook_url, data=body, method="POST")
                request.add_header("Content-Type", "application/json")
                if s.sms_webhook_token:
                    request.add_header("Authorization", "Bearer " + s.sms_webhook_token)
            with urllib.request.urlopen(request, timeout=SMS_TIMEOUT_SECONDS) as response:
                return 200 <= response.status < 300
        except (OSError, ValueError, http.client.HTTPException) as error:
            log.warning("SMS to %s not sent: %s", mask_phone(to), error)
            return False

    def _send_budgetsms(self, to: str, text: str) -> bool:
        """One GET. The answer's text says how it went - "OK <SMS id>" or
        "ERR <code>" - not its HTTP status."""
        s = self.settings
        query = urllib.parse.urlencode({
            "username": s.budgetsms_username, "userid": s.budgetsms_userid, "handle": s.budgetsms_handle,
            "from": s.budgetsms_from, "to": "".join(c for c in to if c.isdigit()), "msg": text})
        try:
            with urllib.request.urlopen(f"{BUDGETSMS_URL}?{query}", timeout=SMS_TIMEOUT_SECONDS) as response:
                answer = response.read(200).decode("utf-8", "replace").split()
        except (OSError, http.client.HTTPException) as error:
            log.warning("SMS to %s not sent: %s", mask_phone(to), error)
            return False
        result, detail = (answer + ["", ""])[:2]
        if result == "OK":
            # The id is what BudgetSMS asks for when an SMS did not arrive.
            log.info("SMS to %s handed to BudgetSMS, id %s", mask_phone(to), detail)
            return True
        if result == "ERR":
            log.warning("SMS to %s not sent: BudgetSMS error %s (%s)", mask_phone(to), detail,
                        BUDGETSMS_ERRORS.get(detail, "see its error codes"))
        else:
            log.warning("SMS to %s not sent: BudgetSMS answered neither OK nor ERR", mask_phone(to))
        return False

    def _to_outbox(self, entry: dict) -> bool:
        entry["at"] = int(time.time())
        try:
            with self._outbox_lock:
                with open(self.settings.outbox, "a", encoding="utf-8") as out:
                    out.write(json.dumps(entry) + "\n")
        except OSError as error:
            log.warning("%s not written to the outbox: %s", entry["channel"], error)
            return False
        return True


def mask_email(address: str) -> str:
    """"erin@example.org" -> "e***@example.org": enough to recognise, not to read."""
    name, _, domain = address.partition("@")
    return (name[:1] + "***@" + domain) if domain else "***"


def mask_phone(number: str) -> str:
    """"+491512345678" -> "+49 ••• 78"."""
    digits = "".join(c for c in number if c.isdigit())
    return f"+{digits[:2]} ••• {digits[-2:]}" if len(digits) >= 4 else "•••"
