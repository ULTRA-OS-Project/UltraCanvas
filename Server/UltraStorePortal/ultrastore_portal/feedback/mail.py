"""The mail the feedback board sends: the team's answer to whoever sent the
item or wrote to a mailbox, and an item forwarded to a colleague. Both go out by the portal's own
mail (ULTRASTORE_PORTAL_SMTP_URL, _MAIL_FROM). Where the portal has no mail
server - a developer's machine, which prints its mail to the log - nothing
of the board is sent or printed: a mail names a person's address, and an
item must not read "forwarded" when nothing left the machine.

`answer_mail` (for Help `help_mail`, and `mailbox_mail` where a mail is answered) writes the first of the two in the sender's language
(mail_texts.json, beside this file; English for a language it has not).
"""

from __future__ import annotations

import logging

from django.conf import settings
from django.core.mail import EmailMessage
from django.db import transaction
from django.urls import reverse

from .constants import mail_texts

log = logging.getLogger("ultrastore_portal.feedback.mail")


def configured() -> bool:
    """Whether a mail really leaves: not with the backend that prints it."""
    return not settings.EMAIL_BACKEND.endswith("console.EmailBackend")


def send_after_commit(to: str, subject: str, text: str, reply_to: str = "", *, sender: str | None = None, headers: dict[str, str] | None = None, failed=None) -> None:
    """After the answer is kept: a mail server that is down fails no
    request. `failed` is called then, where something is to be done about it."""
    def send() -> None:
        try:
            EmailMessage(subject, text, sender, [to], reply_to=[reply_to] if reply_to else None, headers=headers).send()
        except Exception:   # noqa: BLE001 - whatever the mail server says
            log.warning("a mail could not be sent")
            if failed is not None:
                failed()
    transaction.on_commit(send)


def one_line(text: str) -> str:
    """A header's value: what a person typed never starts a header of its own."""
    return " ".join(text.split())


def frame(language: str) -> dict[str, str]:
    texts = mail_texts()
    return texts.get(language) or texts.get(language.split("-")[0]) or texts["en"]


def answer_mail(item: dict, answer: str, language: str) -> tuple[str, str]:
    """The subject and the text of the mail that carries the team's answer."""
    title = one_line(item["title"])
    words = frame(language)
    return (f"[UltraFeedback #{item['id']}] {title}",
            words["intro"].replace("{title}", title) + "\n\n" + answer.strip() + "\n\n-- \n" + words["outro"] + "\n")


def help_mail(item: dict, answer: str, link: str, language: str, began: bool = False) -> tuple[str, str]:
    """The same for a conversation of Help, with the way back to it;
    `began`: the team wrote first."""
    title = one_line(item["title"])
    words = frame(language)
    return (f"[ULTRA OS #{item['id']}] {title}",
            words["help_began" if began else "help_intro"].replace("{title}", title) + "\n\n" + answer.strip() + "\n\n-- \n" + words["help_outro"] + "\n" + link + "\n")


def mailbox_mail(item: dict, answer: str, language: str) -> tuple[str, str]:
    """The same for somebody who wrote a mail: they answer it, and read
    where to go with what a mail is not enough for."""
    title = one_line(item["title"])
    subject = title if title.lower().startswith(("re:", "aw:", "antw:", "sv:", "vs:")) else f"Re: {title}"
    return (subject, answer.strip() + "\n\n-- \n" + f"ULTRA OS #{item['id']}\n" + frame(language)["help_mail_outro"] + "\n" + settings.BASE_URL + reverse("store:help") + "\n")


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
    # `answerable`: the sender still has an account, and its address is this mail's Reply-To.
    lines.append("Answering this mail writes to the sender." if answerable else
                 "The sender's account is gone, so there is no address to answer: the item's thread is all there is.")
    lines.append("The item is marked as forwarded in UltraFeedback.")
    return f"[UltraFeedback #{item['id']}] {one_line(item['title'])}", "\n".join(lines) + "\n"
