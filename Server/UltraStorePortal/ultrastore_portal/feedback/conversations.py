"""Help: a person's question to the team, as one conversation.

A conversation is an item of the kind *support* - always private, never on
the board, in a search or in a vote - with a row of its own beside it (Help)
that says what it is about, how it came, and where whoever has no account
reads it. What is different from the other kinds:

- **It knows who is talking** (`trust`): an account that was signed in, an
  address somebody proved to read, or nothing. What support may do to an
  account follows from that, and is checked where it is done
  (accounts/support.py), not where it is shown.
- **It waits for somebody** (`waiting_since`): for the team from the moment
  the person writes until the team answers.
- **A solved one opens again** with the person's answer, for REOPEN_DAYS;
  after that it is a new conversation that names the old one.
- **What it is about is picked** (`about`): an order, the cloud storage, the
  account, an app, a decision - and it has to be the person's own.
- **It does not stay for ever**: HELP_KEEP_DAYS after it was solved the
  words, the files and the address go, and a row without them is left for
  the counting. So they do at once when the account is erased.

Somebody who cannot sign in writes at /help/ (web/help.py): the address is
proved by a link that is mailed to it, and the conversation has an address
of its own with a secret, as an order has. A mail to one of the team's
mailboxes is one too (mailboxes.py): it proves nothing, and is answered by
mail.
"""

from __future__ import annotations

import datetime as dt
import secrets
from collections import Counter

from django.conf import settings
from django.core import signing
from django.db import transaction
from django.db.models import Q
from django.urls import reverse
from django.utils import timezone

from ..accounts import addresses
from . import mail, services
from .constants import SUPPORT
from .models import Attachment, Entry, Follow, Help, Item, Reply

REOPEN_DAYS = 30
LINK_SALT = "ultrastore-portal.help-address"
LINK_SECONDS = 24 * 3600
PER_ADDRESS_A_DAY = 5
OPEN_MINUTES = 5            # how long somebody who opened one is said to have it open
FITS = 0.5                  # how much of a question a standard reply must have to be shown before it is sent
KINDS_OF_ABOUT = ("order", "storage", "account", "app", "decision")
DECISIONS = ("publisher", "app", "release", "review", "affiliate", "storage")
GUEST = "Guest"             # what the team reads beside the words of somebody without an account
ACCOUNT, ADDRESS, NOTHING = "account", "address", "nothing"


class Refused(Exception):
    """What a conversation does not allow: a code for a program, words for a person."""

    def __init__(self, code: str, words: str, status: int = 400) -> None:
        super().__init__(words)
        self.code, self.status = code, status


# ------------------------------------------------------ what it is about

def _orders(user, email: str = ""):
    """What an account bought, or - without one - what was paid for under
    an address somebody proved to read: its receipts went there."""
    from ..billing.models import Order
    from ..billing.services import bought_by, paid_under

    return bought_by(user) if user is not None else Order.objects.filter(pk__in=paid_under(email)).order_by("-paid_at")


def _apps(user):
    from ..store.models import App, PublisherMember

    return App.objects.filter(publisher__members__user=user, publisher__members__role__in=PublisherMember.APPS).order_by("name")


def _decision_is_theirs(user, what: str, ref: str) -> bool:
    from ..affiliates.models import AffiliateProfile
    from ..reviews.models import AppReview
    from ..store.models import Publisher, Release

    if what == "storage":
        return not ref
    if what == "publisher":
        return Publisher.objects.filter(slug=ref, members__user=user).exists()
    if what == "app":
        return _apps(user).filter(app_id=ref).exists()
    if not ref.isdecimal():
        return False
    found = {"release": lambda: Release.objects.filter(pk=ref, app__publisher__members__user=user),
             "review": lambda: AppReview.objects.filter(pk=ref, author=user),
             "affiliate": lambda: AffiliateProfile.objects.filter(pk=ref, user=user)}
    return found[what]().exists()


def read_about(text: str, user=None, email: str = "") -> tuple[str, str]:
    """What was picked, "order:k3…" or "storage", as (kind, which). Which
    one is taken only from the account it belongs to: somebody else's order
    and none at all read the same. A proved address without an account
    (`email`) names the orders paid for under it, and else only a kind: an
    address proves no more."""
    kind, _, ref = (text or "").strip().partition(":")
    if not kind:
        return "", ""
    if kind not in KINDS_OF_ABOUT or len(ref) > 120:
        raise Refused("bad_about", "A question is about one of " + ", ".join(KINDS_OF_ABOUT))
    if not ref or (user is None and kind != "order"):
        return kind, ""
    what, _, which = ref.partition(":")
    mine = (_orders(user, email).filter(public_id=ref).exists() if kind == "order"
            else _apps(user).filter(app_id=ref).exists() if kind == "app"
            else what in DECISIONS and _decision_is_theirs(user, what, which) if kind == "decision" else False)
    if not mine:
        raise Refused("no_such_thing", "There is nothing of yours with that name", 404)
    return kind, ref


def titles_of(rows) -> dict[tuple[str, str], str]:
    """about_title for a whole list, the orders and the apps in one query each."""
    from ..billing.models import Order
    from ..store.models import App

    asked = {(row.about_kind, row.about_ref) for row in rows if row.about_ref}
    orders = {order.public_id: order for order in Order.objects.filter(public_id__in=[ref for kind, ref in asked if kind == "order"])}
    apps = dict(App.objects.filter(app_id__in=[ref for kind, ref in asked if kind == "app"]).values_list("app_id", "name"))
    out = {("order", ref): _bought(orders.get(ref)) for kind, ref in asked if kind == "order"}
    out.update({("app", ref): apps.get(ref, ref) for kind, ref in asked if kind == "app"})
    return out


def _bought(order) -> str:
    return "" if order is None else f"{order.app_name}, {order.paid_at:%Y-%m-%d}" if order.paid_at else order.app_name


def about_title(kind: str, ref: str) -> str:
    """What it is about in words, as it reads today; empty for a kind without a which."""
    from ..billing.models import Order
    from ..store.models import App, Publisher, Release

    if not ref:
        return ""
    if kind == "order":
        return _bought(Order.objects.filter(public_id=ref).first())
    what, _, which = ref.partition(":") if kind == "decision" else (kind, "", ref)
    if what == "app":
        return App.objects.filter(app_id=which).values_list("name", flat=True).first() or which
    if what == "publisher":
        return Publisher.objects.filter(slug=which).values_list("name", flat=True).first() or which
    if what == "release":
        release = Release.objects.filter(pk=which).select_related("app").first()
        return f"{release.app.name} {release.version}" if release is not None else which
    return what


def choices(user=None, email: str = "", asked: str = "") -> list[tuple[str, str]]:
    """What the help page's list offers a person: their own, and the
    decision the link they followed was about (`asked`)."""
    out = [("order:" + order.public_id, f"My purchase of {order.app_name}, {order.paid_at:%d %b %Y}") for order in _orders(user, email)[:50]]
    out += [("account", "My account and signing in"), ("storage", "My cloud storage")]
    if user is None:
        return [*out, *([] if out[0][0].startswith("order:") else [("order", "Something I bought")]), ("app", "An app I publish"), ("decision", "A decision I got")]
    out += [("app:" + app.app_id, f"My app {app.name}") for app in _apps(user)[:50]]
    if asked.startswith("decision:"):
        try:
            kind, ref = read_about(asked, user)
            out.append((asked, f"The decision on {about_title(kind, ref)}"))
        except Refused:
            pass
    return [*out, ("decision", "A decision I got")]


# ------------------------------------------------------- the conversation

def trust(row: Help) -> str:
    """Who is known to be talking: an account, an address that was proved
    to be theirs to read, or nobody. (An erased account is nobody.)"""
    if row.item.author_id is not None:
        return ACCOUNT
    return ADDRESS if row.email and row.confirmed_at is not None and row.channel != Help.MAIL else NOTHING


def link(row: Help) -> str:
    """The conversation's page. With an account it opens for who is signed
    in to it; without one the secret opens it."""
    url = settings.BASE_URL + reverse("store:help_conversation", args=[row.public_id])
    return url if row.item.author_id is not None else f"{url}?secret={row.secret}"


@transaction.atomic
def begin(*, title: str, body: str, author=None, email: str = "", about: str = "", channel: str = Help.APP, language: str = "", fields: dict | None = None,
          product: str = "", product_other: str = "", component: str = "", continues: int = 0, mailbox: str = "") -> Item:
    """A person's question: of an account, or - `email`, which the caller
    saw proved - of somebody who reads that address. By mail (`mailbox`) it
    is an address somebody wrote into it, and proves nothing."""
    kind, ref = read_about(about, author, email)
    before = None
    if continues:
        before = Item.objects.filter(pk=continues, kind=SUPPORT).filter(Q(author=author) if author is not None else Q(help__email=email, author=None)).first()
        if before is None:
            raise Refused("no_such_item", "There is no such conversation of yours", 404)
    now = timezone.now()
    owner = services.owner_of(product)
    item = Item.objects.create(kind=SUPPORT, private=True, title=title, body=body, author=author, author_name=services.shown_name(author) if author else GUEST,
                               fields=fields or {}, product=product, product_other=product_other, component=component, assignee=owner,
                               language=language, created_at=now, updated_at=now)
    Help.objects.create(item=item, about_kind=kind, about_ref=ref, channel=channel, mailbox=mailbox, email="" if author else email.strip().lower(),
                        confirmed_at=None if author or not email or channel == Help.MAIL else now, waiting_since=now, continues=before)
    if author is not None:
        Follow.objects.create(item=item, user=author)
        services.mark_seen(item, author)
    return item


@transaction.atomic
def begin_by_team(*, who: dict, author, title: str, body: str, about: str = "", mailed: bool = True) -> Item:
    """The team writes first: to an account, which finds it among its own
    conversations and in its mail (`mailed` false: whoever calls mails its
    own words). The first words are an answer, so the person's own text is
    empty."""
    kind, ref = read_about(about, author)
    now = timezone.now()
    item = Item.objects.create(kind=SUPPORT, private=True, title=title, body="", author=author, author_name=services.shown_name(author),
                               status="clarifying", created_at=now, updated_at=now)
    Help.objects.create(item=item, about_kind=kind, about_ref=ref, channel=Help.TEAM)
    Follow.objects.create(item=item, user=author)
    services.mark_seen(item, author)
    services.add_entry(item, kind=Entry.COMMENT, author_name=who["name"], staff=True, body=body, operator=who["id"])
    if mailed:
        tell(item, body, always=True)
    return item


def tell(item: Item, said: str, *, always: bool = False) -> None:
    """The team's answer by mail, in the person's language, with the way
    back to the conversation. Somebody with an account can have turned the
    answers' mails off; somebody without one has nothing else. A mail is
    answered by mail."""
    row = item.help
    if row.channel == Help.MAIL:
        from . import mailboxes

        mailboxes.send(item, said)
        return
    author = item.author
    to = author.email if author is not None and author.is_active else "" if author is not None else row.email if trust(row) == ADDRESS else ""
    if not to or not mail.configured() or (author is not None and not always and not services.wants_mail(author)):
        return
    subject, words = mail.help_mail({"id": item.pk, "title": item.title}, said, link(row), item.language or "en", began=always)
    mail.send_after_commit(to, subject, words)


@transaction.atomic
def answer(item: Item, *, body: str, author=None) -> dict:
    """The person writes on: it waits for the team again. A solved one
    opens again within REOPEN_DAYS; later it is a new conversation."""
    row = Help.objects.select_for_update().get(item=item)
    if item.status == "solved":
        if row.solved_at is not None and row.solved_at < timezone.now() - dt.timedelta(days=REOPEN_DAYS):
            raise Refused("solved_long_ago", "This was solved a while ago. Write a new question, and name this one in it.", 409)
    entry = services.add_entry(item, kind=Entry.COMMENT, author=author, author_name=item.author_name, staff=False, body=body)
    if item.status in ("solved", "clarifying"):
        services.change_status(item, "in_progress" if item.assignee or item.status == "clarifying" else "new", author_name=item.author_name)
    if row.waiting_since is None:
        row.waiting_since = timezone.now()
    row.save(update_fields=["waiting_since"])
    return entry


def answered(item: Item) -> None:
    """The team wrote to the person: nothing waits for the team here."""
    Help.objects.filter(item=item).update(waiting_since=None)


def status_changed(item: Item, status: str) -> None:
    """After every change of a conversation's status (services.py)."""
    changes: dict = {"solved_at": timezone.now() if status == "solved" else None}
    if status in ("solved", "clarifying"):
        changes["waiting_since"] = None
    Help.objects.filter(item=item).update(**changes)


def waiting():
    """What waits for the team, the longest first."""
    return Help.objects.filter(waiting_since__isnull=False).select_related("item").order_by("waiting_since", "pk")


# ------------------------------------------------------- who has it open

def open_for(item: Item, who: dict) -> dict:
    """Somebody of the team looks at it: the others see who, and since when.
    What it answers is who had it open before."""
    row = item.help
    before = opened_by(row, who)
    if not before or row.opened_id == who["id"]:
        Help.objects.filter(pk=row.pk).update(opened_id=who["id"], opened_name=who["name"], opened_at=timezone.now())
    return before


def opened_by(row: Help, who: dict) -> dict:
    """Who else has it open now, or {}."""
    if row.opened_at is None or row.opened_id == who["id"] or row.opened_at < timezone.now() - dt.timedelta(minutes=OPEN_MINUTES):
        return {}
    return {"name": row.opened_name, "since": services.iso(row.opened_at)}


# ------------------------------------------------------- answers to offer

def fitting(question: str, language: str = "", most: int = 3) -> list[dict]:
    """The standard replies for Help the team marked as *may be shown* whose
    words are the question's, in the person's language where there is one:
    shown before a question is sent."""
    asked, tag = _terms(question), language.lower()
    rows = []
    for row in Reply.objects.filter(shown=True) if asked else ():
        if SUPPORT not in (row.kinds or []):
            continue
        said = {code.lower(): text for code, text in (row.texts or {}).items()}
        text = said.get(tag) or said.get(tag.split("-")[0]) or row.body
        rows.append((row, text, asked & _terms(f"{row.title} {row.body} {text}")))
    # A word counts for as much as it tells the replies apart: one that is
    # in most of them ("you", "Ihre") says nothing about which one fits.
    often = Counter(term for _, _, terms in rows for term in terms)
    found = [(-sum(1 / often[term] for term in terms if often[term] <= max(1, len(rows) // 3)), row.position, {"id": row.reply_id, "text": text}) for row, text, terms in rows]
    return [answer for score, _, answer in sorted(found, key=lambda entry: entry[:2])[:most] if score <= -FITS]


def _terms(text: str) -> set[str]:
    """The words of a text from three letters on; of a language that writes
    without blanks (Chinese, Japanese, Thai), each two letters in a row."""
    terms: set[str] = set()
    for word in "".join(ch if ch.isalnum() else " " for ch in text.lower()).split():
        if "\u0e00" <= word[0] <= "\u0eff" or "\u3040" <= word[0] <= "\u9fff":
            terms.update(word[i:i + 2] for i in range(len(word) - 1))
        elif len(word) >= 3:
            terms.add(word)
    return terms


# ------------------------------------------------ an address is proved

def address_link(email: str, about: str = "") -> str:
    """The link that is mailed to an address: whoever opens it reads that
    address. It is good for a day, and nothing is kept until they write."""
    token = signing.dumps({"e": email.strip().lower(), "a": about}, salt=LINK_SALT, compress=True)
    return settings.BASE_URL + reverse("store:help_write", args=[token])


def address_of(token: str) -> tuple[str, str] | None:
    try:
        said = signing.loads(token, salt=LINK_SALT, max_age=LINK_SECONDS)
        return str(said["e"]), str(said["a"])
    except (signing.BadSignature, KeyError, TypeError, ValueError):
        return None


def of_address(email: str) -> list[Item]:
    """The conversations somebody without an account has at an address."""
    found = Item.objects.filter(kind=SUPPORT, author=None, help__email=email, help__confirmed_at__isnull=False, help__emptied_at=None).exclude(help__channel=Help.MAIL) \
        .select_related("help").order_by("-updated_at")[:40]
    return [item for item in found if addresses.same(item.help.email, email)][:20]


def begun_today(email: str) -> int:
    """(Not by mail: anybody can write another's address into one.)"""
    return Help.objects.filter(email=email, item__created_at__gte=timezone.now() - dt.timedelta(days=1)).exclude(channel=Help.MAIL).count()


def by_secret(public_id: str, secret: str) -> Item | None:
    row = Help.objects.filter(public_id=public_id).select_related("item").first()
    return row.item if row is not None and row.secret and row.item.author_id is None and row.channel != Help.MAIL and secrets.compare_digest(row.secret.encode(), (secret or "").encode()) else None


# -------------------------------------------------------- what is not kept

def empty(row: Help) -> None:
    """The words, the files and the address go; that there was a
    conversation, when, about what kind of thing and how it ended stays."""
    item = row.item
    hashes = set(item.attachments.values_list("sha256", flat=True))
    item.attachments.all().delete()
    item.mails.all().delete()
    item.entries.exclude(kind=Entry.STATUS).delete()
    item.entries.update(author=None, author_name="")
    Item.objects.filter(pk=item.pk).update(title="(no longer kept)", body="", status="solved", fields={}, author=None, author_name=services.FORMER_NAME, comments=0)
    Help.objects.filter(pk=row.pk).update(email="", secret="", about_ref="", waiting_since=None, emptied_at=timezone.now())
    for sha256 in hashes:
        if not Attachment.objects.filter(sha256=sha256).exists():
            transaction.on_commit(lambda path=services.attachment_path(sha256): path.unlink(missing_ok=True))


def maintain() -> int:
    """The daily part: what was solved HELP_KEEP_DAYS ago is emptied, and
    what nobody wrote a word in for as long, solved or not."""
    before = timezone.now() - dt.timedelta(days=settings.HELP_KEEP_DAYS)
    over = Help.objects.filter(Q(item__status="solved", solved_at__lt=before) | Q(item__updated_at__lt=before), emptied_at=None)
    count = 0
    for row in over.select_related("item"):
        with transaction.atomic():
            empty(row)
        count += 1
    return count


def describe(item: Item, *, who: dict | None = None, titles: dict | None = None) -> dict:
    """What is beside a conversation: for its person, and - `who` - for the
    team, of whom each reads only what their roles open. `titles`: of a list,
    looked up before (titles_of)."""
    row = item.help
    title = (titles or {}).get((row.about_kind, row.about_ref))
    if title is None:
        title = about_title(row.about_kind, row.about_ref)
    out = {"channel": row.channel, "mailbox": row.mailbox, "about": {"kind": row.about_kind, "id": row.about_ref, "title": title}, "waiting_for_you": item.status == "clarifying",
           "continues": row.continues_id or 0, "solved_at": services.iso(row.solved_at)}
    if who is None:
        return out
    may = set(who["permissions"])
    area = {"order": "orders.read", "app": "store.read", "storage": "people.read", "account": "people.read"}.get(row.about_kind, "")
    if row.about_kind == "decision":
        area = {"storage": "people.read", "review": "reports.read", "affiliate": "programmes.read"}.get(row.about_ref.partition(":")[0], "store.read")
    closed = bool(row.about_ref and area and area not in may)
    if closed:
        out["about"] = {"kind": row.about_kind, "id": "", "title": ""}
    return {**out, "closed": closed, "trust": trust(row), "email": row.email if "people.read" in may else "", "waiting_since": services.iso(row.waiting_since),
            "opened": opened_by(row, who)}

