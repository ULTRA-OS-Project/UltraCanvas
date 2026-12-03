"""The mail the feedback service sends: the team's answer to whoever sent
the item, and an item forwarded to a colleague. One function,
`send(to, subject, text, reply_to)`, over SMTP from the settings' URL. With
no URL there is no mailer and nothing is sent - not logged either: a mail
names a person's address. The same shape as the marketplace service's
mail.py.

`answer_mail` writes the first of the two in the sender's language
(mail_texts.json, beside this file; English for a language it has not)."""

from __future__ import annotations

import json
import smtplib
from email.message import EmailMessage
from importlib import resources
from typing import Callable
from urllib.parse import unquote, urlparse

Mailer = Callable[[str, str, str, str], None]


def smtp_mailer(url: str, mail_from: str) -> Mailer:
    parts = urlparse(url)
    host, port = parts.hostname or "localhost", parts.port or (465 if parts.scheme == "smtps" else 587)
    user, password = unquote(parts.username or ""), unquote(parts.password or "")

    def send(to: str, subject: str, text: str, reply_to: str = "") -> None:
        message = EmailMessage()
        message["From"], message["To"], message["Subject"] = mail_from, to, subject
        if reply_to:
            message["Reply-To"] = reply_to
        message.set_content(text)
        if parts.scheme == "smtps":
            server: smtplib.SMTP = smtplib.SMTP_SSL(host, port, timeout=20)
        else:
            server = smtplib.SMTP(host, port, timeout=20)
            server.starttls()
        with server:
            if user:
                server.login(user, password)
            server.send_message(message)
    return send


def mailer_from_settings(smtp_url: str, mail_from: str) -> Mailer | None:
    return smtp_mailer(smtp_url, mail_from) if smtp_url else None


def one_line(text: str) -> str:
    """A header's value: what a person typed never starts a header of its own."""
    return " ".join(text.split())


def frame(language: str) -> dict[str, str]:
    texts = json.loads(resources.files(__package__).joinpath("mail_texts.json").read_text(encoding="utf-8"))
    return texts.get(language) or texts.get(language.split("-")[0]) or texts["en"]


def answer_mail(item: dict, answer: str, language: str) -> tuple[str, str]:
    """The subject and the text of the mail that carries the team's answer."""
    title = one_line(item["title"])
    words = frame(language)
    return (f"[UltraFeedback #{item['id']}] {title}",
            words["intro"].replace("{title}", title) + "\n\n" + answer.strip() + "\n\n-- \n" + words["outro"] + "\n")


def forward_mail(item: dict, note: str, by: str, product: str, answerable: bool) -> tuple[str, str]:
    """An item handed to a colleague outside the feedback team, with what
    its sender wrote. In English: it is the team's own mail."""
    lines = [f"{by} forwarded this UltraFeedback item to you.", ""]
    if note.strip():
        lines += [note.strip(), ""]
    lines += [f"Item {item['id']}: {one_line(item['title'])}", f"Kind: {item['kind']}"]
    if product:
        lines.append(f"About: {product}")
    lines += [f"From: {item['author_name']}", "", item["body"], ""]
    for name, value in item.get("fields", {}).items():
        lines += [name + ":", value, ""]
    # `answerable`: the sender's address is known, and is this mail's Reply-To.
    lines.append("Answering this mail writes to the sender." if answerable else
                 "The sender's email address is not known to the feedback service yet: answer them in UltraFeedback Admin.")
    lines.append("The item is marked as forwarded in UltraFeedback.")
    return f"[UltraFeedback #{item['id']}] {one_line(item['title'])}", "\n".join(lines) + "\n"
