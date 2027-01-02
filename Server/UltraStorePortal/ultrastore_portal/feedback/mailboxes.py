"""The support mailboxes - support@, abuse@, dsa@, privacy@, security@ -
read over IMAP every few minutes (`ultrastore-portal feedback mail`, a
timer): each mail is a conversation of Help, and the team's answer goes out
as mail from the same mailbox.

- **A sender's address proves nothing.** A conversation by mail has the
  trust *nothing* (conversations.trust): no account is opened from it and
  nothing is done to one. The answer's last lines say where somebody proves
  the address: on the help page.
- **What belongs to what** is held by the mails' Message-IDs, and only when
  the address is the conversation's: whoever else was copied in begins one
  of their own.
- **Nothing is lost quietly.** What is not taken - an automatic answer, a
  newsletter to support@, one of a flood - stays unread in the mailbox; what
  is taken is marked as read there. Nothing is deleted there: how long the
  mailbox keeps its mails is set where it lives.
- **A mail of ours that comes back** is noted in its conversation, which
  then waits for the team again.
- **No mail is sent by itself**: no "we got your mail". So nothing goes to
  an address somebody made up, and two programs never answer each other.

The mailboxes begin with what comes after they were set up; what was in them
before is not taken.
"""

from __future__ import annotations

import datetime as dt
import email
import hashlib
import imaplib
import logging
import mimetypes
import re
import secrets
import ssl
from collections import Counter
from contextlib import contextmanager
from dataclasses import dataclass, field
from email import policy
from email.utils import parseaddr
from html.parser import HTMLParser

from django.conf import settings
from django.core.validators import validate_email
from django.db import InterfaceError, OperationalError, transaction
from django.utils import timezone

from ..accounts import addresses
from . import conversations, mail, services
from .constants import TEXT_CHARS
from .models import Entry, Help, Item, Mail, Mailbox

log = logging.getLogger("ultrastore_portal.feedback.mailboxes")

A_RUN = 200                 # mails of one mailbox in one run; the rest in the next
A_DAY = 500                 # mails of one mailbox taken in 24 hours: a flood fills no disk
A_SENDER_A_DAY = 50         # of one address; from PER_ADDRESS_A_DAY conversations on they are written into the last one
WHOLE_BYTES = 30 * 1024 * 1024      # a larger mail is taken without its files
PART_BYTES = 256 * 1024
PARTS = 200
LOGO_BYTES = 10 * 1024      # a picture within the text and as small as this is somebody's logo
SECONDS = 30
NOTED_BY = "The mailbox"

# What became of a mail. The first four are taken; the others stay unread.
BEGUN, JOINED, RETURNED, TWICE = "new", "joined", "returned", "twice"
OURS, AUTOMATIC, BULK, SPAM, NOBODY, TOO_MANY, UNREADABLE = "ours", "automatic", "bulk", "spam", "no sender", "too many", "unreadable"
TAKEN = (BEGUN, JOINED, RETURNED, TWICE)


class Trouble(Exception):
    """A mailbox that cannot be read, in words for whoever runs the portal."""


# ------------------------------------------------------------ the mailboxes

def listed() -> list[dict]:
    """The mailboxes there are, with what is wrong with one."""
    rows = {row.name: row for row in Mailbox.objects.all()} if settings.MAILBOXES else {}
    out = []
    for name, box in settings.MAILBOXES.items():
        row = rows.get(name)
        out.append({"name": name, "address": box["address"], "read_at": services.iso(row.read_at if row else None), "trouble": row.trouble if row else ""})
    return out


def silent() -> list[dict]:
    """Those that could not be read for an hour and more: nobody of the team
    hears of a question that stays in one."""
    before = services.iso(timezone.now() - dt.timedelta(hours=1))
    return [box for box in listed() if box["trouble"] and box["read_at"] < before]


def address_of(name: str) -> str:
    return settings.MAILBOXES[name]["address"] if name in settings.MAILBOXES else settings.SUPPORT_EMAIL


def _ours() -> set[str]:
    return {addresses.plain(a) for a in (settings.SUPPORT_EMAIL, parseaddr(settings.DEFAULT_FROM_EMAIL)[1], *(box["address"] for box in settings.MAILBOXES.values()))}


# --------------------------------------------------------- what a mail says

@dataclass
class Letter:
    """A mail as the portal reads it."""
    message_id: str = ""
    answers: list[str] = field(default_factory=list)        # the Message-IDs it names as what it answers
    sender: str = ""
    says_from: str = ""                                     # the From address, where answers are wanted elsewhere
    subject: str = ""
    text: str = ""
    language: str = ""
    files: list[tuple[str, bytes]] = field(default_factory=list)
    without: list[str] = field(default_factory=list)        # the files that were not taken
    left: str = ""                                          # why it is not taken, or ""
    came_back: str = ""                                     # the Message-ID of the mail that could not be delivered
    because: str = ""


CONTROL = re.compile(r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f\ud800-\udfff\u202a-\u202e\u2066-\u2069]")
MESSAGE_ID = re.compile(r"<[!-;=?-~]{1,250}>")
CHARSET = re.compile(r"(?i)^(utf-?8|utf-?16(le|be)?|us-ascii|ascii|iso-?\d|iso_|latin|windows-|cp\d|koi8|gb|big5|euc|shift|sjis|mac|tis|ks|hz)[\w-]*$")


def _clean(text: str) -> str:
    return CONTROL.sub("", text.replace("\r\n", "\n").replace("\r", "\n").replace("\xa0", " ")).strip()


def _header(message, name: str) -> str:
    """One header, unfolded and decoded; empty where it is written so badly that it cannot be read."""
    try:
        return mail.one_line(_clean(str(message.get(name) or "")))
    except Exception:   # noqa: BLE001 - email.policy fails on some broken headers, each in its own way
        return ""


def _address(message, name: str) -> str:
    """The first address of a header. From the header's own parts: a name can
    be written so that it reads like another address."""
    try:
        address = addresses.plain(message[name].addresses[0].addr_spec)
        validate_email(address)
    except Exception:   # noqa: BLE001 - none, or none that email.policy or anybody else can read
        return ""
    return address if len(address) <= 254 else ""


class _Words(HTMLParser):
    """The text of a mail that is only there as a web page, with the address behind each link."""
    BREAKS = frozenset("p div br tr li ul ol table h1 h2 h3 h4 h5 h6 blockquote pre hr".split())
    HIDDEN = frozenset(("script", "style", "head", "title", "template"))

    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.out: list[str] = []
        self.hidden = 0
        self.link, self.said = "", ""

    def handle_starttag(self, tag, attrs):
        if tag in self.HIDDEN:
            self.hidden += 1
        elif tag in self.BREAKS:
            self.out.append("\n")
        elif tag == "a":
            self.link, self.said = next((value or "" for key, value in attrs if key == "href"), ""), ""

    def handle_endtag(self, tag):
        if tag in self.HIDDEN:
            self.hidden = max(0, self.hidden - 1)
        elif tag in self.BREAKS:
            self.out.append("\n")
        elif tag == "a":
            if self.link.startswith(("http://", "https://")) and self.link.rstrip("/") not in self.said:
                self.out.append(f" ({self.link[:500]})")
            self.link = ""

    def handle_data(self, data):
        if not self.hidden:
            self.out.append(re.sub(r"\s+", " ", data))
            self.said += data


def _words_of_page(page: str) -> str:
    reader = _Words()
    reader.feed(page[:1024 * 1024])
    reader.close()
    text = re.sub(r"[ \t]*\n[ \t]*", "\n", "".join(reader.out))
    return re.sub(r"\n{3,}", "\n\n", text).strip()


def _bytes_of(part) -> bytes:
    if part.get_content_maintype() == "message":    # a mail within the mail, or a report a program wrote
        inner = part.get_payload()
        return b"\n".join(one.as_bytes() for one in inner) if isinstance(inner, list) else str(inner).encode("utf-8", "replace")
    return part.get_payload(decode=True) or b""


def _text_of(part) -> str:
    charset = part.get_content_charset() or "utf-8"
    try:
        return _bytes_of(part).decode(charset if CHARSET.match(charset) else "utf-8", "replace")
    except (LookupError, ValueError):
        return _bytes_of(part).decode("latin-1")


def _read_part(part, letter: Letter, count: list[int]) -> str:
    """The words of a part and of what is in it; its files go to the letter."""
    count[0] += 1
    if count[0] > PARTS:
        return ""
    kind = part.get_content_type()
    if part.is_multipart() and part.get_content_maintype() != "message":
        said = [text for text in (_read_part(one, letter, count) for one in part.get_payload()) if text.strip()]
        # The same in two forms: the plain one comes first.
        return (said[0] if said else "") if kind == "multipart/alternative" else "\n\n".join(said)
    name = part.get_filename() or ""
    if kind in ("text/plain", "text/html") and not name and part.get_content_disposition() != "attachment":
        text = _text_of(part)
        return _clean(text if kind == "text/plain" else _words_of_page(text))
    data = _bytes_of(part)
    if not data or (part.get("Content-ID") and part.get_content_maintype() == "image" and len(data) <= LOGO_BYTES and part.get_content_disposition() != "attachment"):
        return ""
    ending = ".eml" if kind == "message/rfc822" else ".txt" if part.get_content_maintype() == "message" else mimetypes.guess_extension(kind) or ""
    letter.files.append((services.file_name(name) or f"{part.get_content_maintype()}{ending}", data))
    return ""


def own_words(text: str) -> str:
    """An answer without the mail it answers, where that stands under it as
    quoted lines. (What stands between or above them is the person's.)"""
    lines = text.rstrip().split("\n")
    end = len(lines)
    while end and (not lines[end - 1].strip() or lines[end - 1].lstrip().startswith(">")):
        end -= 1
    if end == len(lines):
        return text
    # "On 3 Jan 2027, ULTRA OS wrote:", over one line or two
    start = end
    while start and lines[start - 1].strip():
        start -= 1
    lead = lines[start:end]
    if lead and len(lead) <= 3 and lead[-1].rstrip().endswith(":") and any(ch.isdigit() for ch in "".join(lead)):
        end = start
    return "\n".join(lines[:end]).strip() or text


def _came_back(message) -> tuple[str, str]:
    """Of a report that a mail of ours could not be delivered: which, and why."""
    which, because, failed = "", "", False
    for part in message.walk():
        kind = part.get_content_type()
        if kind == "message/delivery-status":
            for block in part.get_payload() if part.is_multipart() else ():
                failed = failed or _header(block, "Action").lower() == "failed"
                because = because or _header(block, "Diagnostic-Code")
        elif kind == "text/rfc822-headers":
            which = which or _first_id(re.search(r"(?im)^message-id:\s*(<[^>\s]+>)", _text_of(part)))
        elif kind == "message/rfc822" and part.is_multipart():
            which = which or _header(part.get_payload(0), "Message-ID")
    return (which if MESSAGE_ID.fullmatch(which) else "", because[:300]) if failed else ("", "")


def _first_id(found) -> str:
    return found.group(1) if found else ""


def _why_left(message, box: str) -> str:
    """Why a mail is no question to anybody, or ""."""
    if _header(message, "X-Spam-Flag").upper().startswith("YES"):
        return SPAM
    # A program's own report of a mail that did not arrive, or that was opened; one of abuse
    # (report-type=feedback-report) is what abuse@ is there for.
    if message.get_content_type() == "multipart/report" and str(message.get_param("report-type")).lower() in ("delivery-status", "disposition-notification"):
        return AUTOMATIC
    if _header(message, "Auto-Submitted").lower().startswith("auto-replied") or _header(message, "X-Autoreply") or _header(message, "X-Autorespond"):
        return AUTOMATIC
    # Newsletters come to support@; to the others a notice may well come by a system that writes the same headers.
    if box == "support" and (message.get("List-Unsubscribe") or message.get("List-Id") or _header(message, "Precedence").lower() in ("bulk", "list", "junk")):
        return BULK
    return ""


def read_letter(raw: bytes, box: str) -> Letter:
    message = email.message_from_bytes(raw, policy=policy.default)
    letter = Letter(left=_why_left(message, box))
    own = MESSAGE_ID.search(_header(message, "Message-ID"))
    letter.message_id = own.group(0) if own else ""
    letter.answers = list(dict.fromkeys(MESSAGE_ID.findall(_header(message, "In-Reply-To") + " " + _header(message, "References"))))[-40:]
    if letter.left == AUTOMATIC:
        letter.came_back, letter.because = _came_back(message)
    if letter.left:
        return letter
    sender, wanted, ours = _address(message, "From"), _address(message, "Reply-To"), _ours()
    if sender in ours:
        letter.left = OURS
        return letter
    letter.sender = wanted if wanted and wanted not in ours else sender
    if not letter.sender:
        letter.left = NOBODY
        return letter
    letter.says_from = sender if sender != letter.sender else ""
    letter.subject = _header(message, "Subject")[:200] or "(no subject)"
    tag = re.match(r"[A-Za-z]{2,3}(-[A-Za-z0-9]{2,8})*", _header(message, "Content-Language"))
    letter.language = tag.group(0)[:16] if tag else ""
    letter.text = _read_part(message, letter, [0])
    return letter


# ------------------------------------------------- into the conversations

def _key(message_id: str) -> str:
    return hashlib.sha256(message_id.encode()).hexdigest()


def _remember(item: Item, message_id: str, *, key: str = "", sent: bool = False) -> None:
    Mail.objects.create(item=item, key=key or _key(message_id), message_id=message_id, sent=sent)


def _note(item: Item, *lines: str) -> None:
    """What the team should know about a mail, seen by nobody else."""
    said = "\n".join(line for line in lines if line)
    if said:
        services.add_entry(item, kind=Entry.NOTE, author_name=NOTED_BY, staff=True, body=said)


def _mails_today(sender: str) -> int:
    return Mail.objects.filter(sent=False, item__help__email=sender, at__gte=timezone.now() - dt.timedelta(days=1)).count()


def _answered_by(letter: Letter) -> Item | None:
    """The conversation this mail answers, of whoever wrote it or not."""
    found = Mail.objects.filter(key__in=[_key(one) for one in letter.answers]).select_related("item__help").order_by("-at", "-pk").first() if letter.answers else None
    return found.item if found is not None else None


def _last_today(sender: str) -> Item | None:
    """Where the address wrote last, once it has begun as many conversations as one may in a day."""
    today = Item.objects.filter(help__channel=Help.MAIL, help__email=sender, created_at__gte=timezone.now() - dt.timedelta(days=1)).select_related("help").order_by("-pk")
    return today.first() if today.count() >= conversations.PER_ADDRESS_A_DAY else None


@transaction.atomic
def take(box: str, raw: bytes, *, part: bool = False) -> str:
    """One mail of a mailbox; what became of it. `part`: only its beginning
    was fetched, because it is so large."""
    letter = read_letter(raw, box)
    if letter.came_back and _returned(letter):
        return RETURNED
    if letter.left:
        return letter.left
    key = _key(letter.message_id or "\0" + hashlib.sha256(raw).hexdigest())
    if Mail.objects.filter(key=key).exists():
        return TWICE
    if _mails_today(letter.sender) >= A_SENDER_A_DAY:
        return TOO_MANY
    text, notes = letter.text, []
    if letter.says_from:
        notes.append(f"Answers go to {letter.sender}, as the mail asks. It says it comes from {letter.says_from}.")
    asked = _answered_by(letter)
    joins = asked if asked is not None and asked.help.channel == Help.MAIL and addresses.same(asked.help.email, letter.sender) else None
    if asked is not None and joins is None:
        notes.append(f"This mail answers conversation {asked.pk}, and comes from another address than that one.")
    if joins is not None:
        text = own_words(text)
    if len(text) > TEXT_CHARS:
        text = text[:TEXT_CHARS]
        notes.append("The text is longer: the rest is in the mailbox.")
    text = text or "(no text)"
    what, item, continues = BEGUN, None, 0
    if joins is None and (joins := _last_today(letter.sender)) is not None:
        text = f"{letter.subject}\n\n{text}"[:TEXT_CHARS]
    if joins is not None:
        try:
            conversations.answer(joins, body=text)
            what, item = JOINED, joins
        except conversations.Refused:       # solved long ago: a new one that names it
            continues = joins.pk
    if item is None:
        item = conversations.begin(title=letter.subject, body=text, email=letter.sender, channel=Help.MAIL, mailbox=box, language=letter.language, continues=continues)
    _remember(item, letter.message_id, key=key)
    if part:
        letter.without, letter.files = [name for name, _ in letter.files] or ["files"], []
    _keep_files(item, letter)
    if letter.without:
        notes.append("Only in the mailbox: " + ", ".join(letter.without[:20]) + ".")
    _note(item, *notes)
    return what


def _keep_files(item: Item, letter: Letter) -> None:
    room = settings.FEEDBACK_MAX_ATTACHMENTS - item.attachments.count()
    for name, data in letter.files:
        if room < 1 or len(data) > settings.FEEDBACK_MAX_ATTACHMENT_MB * 1024 * 1024:
            letter.without.append(name)
            continue
        services.add_attachment(item, name=name, media_type=mimetypes.guess_type(name)[0] or "application/octet-stream", data=data, author=None)
        room -= 1


def _returned(letter: Letter) -> bool:
    """A mail of ours came back: its conversation waits for the team again."""
    found = Mail.objects.filter(key=_key(letter.came_back), sent=True).select_related("item").first()
    if found is None:
        return False
    _not_arrived(found.item, letter.because)
    return True


def _not_arrived(item: Item, because: str = "") -> None:
    _note(item, "The last answer did not arrive: the mail came back." if because else "The last answer did not arrive.", because)
    Help.objects.filter(item=item, waiting_since=None, emptied_at=None).update(waiting_since=timezone.now())


# ------------------------------------------------------------- the answer

def send(item: Item, said: str) -> None:
    """The team's answer as a mail of the mailbox, held to what it answers."""
    row = item.help
    if not row.email:
        return
    own = address_of(row.mailbox)
    known = [one for one in item.mails.order_by("at", "pk").values_list("message_id", flat=True) if one]
    new = f"<{secrets.token_urlsafe(24)}@{own.rpartition('@')[2]}>"
    headers = {"Message-ID": new}
    if known:
        headers |= {"In-Reply-To": known[-1], "References": " ".join([known[0], *known[1:][-8:]])}
    subject, words = mail.mailbox_mail({"id": item.pk, "title": item.title}, said, item.language or "en")
    _remember(item, new, sent=True)

    def failed() -> None:
        with transaction.atomic():
            _note(item, "The mail server did not take the answer: it was not sent.")
            Help.objects.filter(item=item, waiting_since=None, emptied_at=None).update(waiting_since=timezone.now())

    mail.send_after_commit(row.email, subject, words, sender=f"ULTRA OS <{own}>", headers=headers, failed=failed)


# ------------------------------------------------------------ the reading

@contextmanager
def _connected(box: dict):
    """Signed in and with the folder open, over TLS: the settings take nothing else for another machine."""
    context = ssl.create_default_context()
    if box["tls"] == "always":
        imap = imaplib.IMAP4_SSL(box["host"], box["port"], ssl_context=context, timeout=SECONDS)
    else:
        imap = imaplib.IMAP4(box["host"], box["port"], timeout=SECONDS)
    try:
        if box["tls"] == "start":
            imap.starttls(context)
        try:
            imap.login(box["user"], box["password"])
        except imaplib.IMAP4.error:
            raise Trouble("The mailbox does not accept the name and the password") from None
        state, _ = imap.select('"' + box["folder"].replace("\\", "\\\\").replace('"', '\\"') + '"')
        if state != "OK":
            raise Trouble(f"There is no folder {box['folder']} in the mailbox")
        yield imap
    finally:
        try:
            imap.logout()
        except (OSError, imaplib.IMAP4.error):
            pass


def _number(imap, name: str) -> int:
    found = (imap.response(name)[1] or [None])[0]
    return int(found) if found and found.isdigit() else 0


def _uids(imap, *criteria: str) -> list[int]:
    state, found = imap.uid("SEARCH", None, *criteria)
    if state != "OK":
        raise Trouble("The mailbox does not say which mails there are")
    return sorted(int(one) for one in (found[0] or b"").split())


def _fetch(imap, uid: int) -> tuple[bytes, bool] | None:
    """A mail, and whether that is only its beginning; None: it is gone."""
    _, found = imap.uid("FETCH", str(uid), "(RFC822.SIZE)")
    size = next((int(said.group(1)) for one in found if isinstance(one, bytes) and (said := re.search(rb"RFC822\.SIZE (\d+)", one))), None)
    if size is None:
        return None
    part = size > WHOLE_BYTES
    _, found = imap.uid("FETCH", str(uid), f"(BODY.PEEK[]<0.{PART_BYTES}>)" if part else "(BODY.PEEK[])")
    raw = next((one[1] for one in found if isinstance(one, tuple)), None)
    return None if raw is None else (raw, part)


def read(name: str) -> Counter:
    """What is new in one mailbox; how many of each there were."""
    said: Counter = Counter()
    state, _ = Mailbox.objects.get_or_create(name=name)
    with _connected(settings.MAILBOXES[name]) as imap:
        validity = _number(imap, "UIDVALIDITY")
        if state.uid_validity == 0:             # the first time: from here on
            state.last_uid = max(_uids(imap, "ALL"), default=0)
            said["there before"] = len(_uids(imap, "ALL"))
            new = []
        elif state.uid_validity != validity:    # the server counts anew: what came since the last look, and nothing twice
            state.last_uid = 0
            new = _uids(imap, "SINCE", imaplib.Time2Internaldate((state.read_at or timezone.now()) - dt.timedelta(days=1))[1:12].strip())
        else:
            new = [uid for uid in _uids(imap, "UID", f"{state.last_uid + 1}:*") if uid > state.last_uid]
        Mailbox.objects.filter(pk=state.pk).update(uid_validity=validity, last_uid=state.last_uid)
        today = Mail.objects.filter(sent=False, item__help__mailbox=name, at__gte=timezone.now() - dt.timedelta(days=1)).count()
        for uid in new[:A_RUN]:
            if today + said[BEGUN] + said[JOINED] >= A_DAY:
                raise Trouble(f"More than {A_DAY} mails within a day: the rest waits until tomorrow")
            found = _fetch(imap, uid)
            what = _take_once(name, uid, found) if found is not None else ""
            if what:
                said[what] += 1
            if what in TAKEN:
                imap.uid("STORE", str(uid), "+FLAGS.SILENT", r"(\Seen)")
    return said


def _take_once(name: str, uid: int, found: tuple[bytes, bool]) -> str:
    """A mail and how far the mailbox was read are kept together: one that
    was taken is not taken again, whatever happens then."""
    try:
        with transaction.atomic():
            state = Mailbox.objects.select_for_update().get(name=name)
            if uid <= state.last_uid:       # another run was quicker
                return ""
            what = take(name, found[0], part=found[1])
            Mailbox.objects.filter(pk=state.pk).update(last_uid=uid)
            return what
    except (OperationalError, InterfaceError, OSError):
        raise       # nothing of the mail's: it is taken the next time
    except Exception as broken:     # noqa: BLE001 - one mail that nobody can read must not keep the next from being read
        log.warning("mail %s of the mailbox %s could not be read: %s", uid, name, type(broken).__name__)
        Mailbox.objects.filter(name=name, last_uid__lt=uid).update(last_uid=uid)
        return UNREADABLE


def read_all() -> dict[str, Counter | str]:
    """Every mailbox, each for itself: counts, or what is wrong with it."""
    out: dict[str, Counter | str] = {}
    for name in settings.MAILBOXES:
        try:
            out[name], trouble = read(name), ""
        except Trouble as problem:
            out[name] = trouble = str(problem)
        except (OSError, imaplib.IMAP4.error) as problem:
            out[name] = trouble = f"The mail server cannot be reached or broke off ({type(problem).__name__})"
        now = timezone.now()
        Mailbox.objects.filter(name=name).update(trouble=trouble, **({} if trouble else {"read_at": now}))
    return out
