"""Helping a person: who may open whose page, from what, and what may be
done then (/v1/support/, api/support.py).

**A person's page is opened from something** - a conversation, a report, an
order - or with a reason in words, and each opening stands in the audit log
with it (`person.open`). There is no list of all people: `search` finds an
exact address, order, receipt, licence or conversation.

**Who is talking decides what may be done** (feedback/conversations.py,
`trust`), and it is decided here, not in the application:

| The conversation | opens | and allows |
|---|---|---|
| of an account that was signed in | that account | everything the roles allow |
| by an address somebody proved to read | the account with that address | to take off a lost second factor, and to sign out everywhere; a refund of an order paid for under that address |
| by nobody who is known | nothing | nothing: the answer says how to go on |

Opened from an order, a report or with a reason, it is the team's own doing,
not somebody's wish: everything the roles allow but what only the person can
ask for (a second factor is taken off in a conversation with them).

An operator's account is helped by an admin only. Nobody sets a password,
changes an address or reads a name of a file here: there is no call for it.
"""

from __future__ import annotations

from dataclasses import dataclass

from django.db.models import Q

from ..feedback import conversations
from ..feedback import services as feedback
from ..feedback.constants import SUPPORT
from ..feedback.models import Entry, Help, Item
from ..store.services import report_names
from . import factor_removal, operators, staff, two_factor
from .addresses import account_of, same
from .models import User

CONVERSATION, ORDER, REPORT, REASON = "conversation", "order", "report", "reason"
SOURCES = (CONVERSATION, ORDER, REPORT, REASON)
REASON_CHARS = (4, 200)

# What may be done on a person's page, and what a role must carry for it.
SIGN_OUT, FACTOR, STOP, ALLOW, AMOUNT, WRITE = "sign_out", "factor", "storage_stop", "storage_allow", "storage_amount", "write"
ACTIONS = {SIGN_OUT: "people.help", FACTOR: "people.help", STOP: "reports.handle", ALLOW: "reports.handle", AMOUNT: "money.manage", WRITE: "feedback.answer"}
BY_ADDRESS = (SIGN_OUT, FACTOR)          # what an address that was proved is enough for


class Refused(Exception):
    def __init__(self, status: int, code: str, words: str) -> None:
        super().__init__(words)
        self.status, self.code = status, code


@dataclass
class Source:
    """What a person's page is opened from."""

    kind: str
    ref: str = ""                # the conversation's number, the order's id, the report's number
    words: str = ""              # the reason
    trust: str = ""              # of a conversation: conversations.trust
    user: User | None = None     # whose it is, when that is known
    email: str = ""              # the address, where there is only one
    asked: bool = False          # of a conversation: the person wrote to the team in it

    def said(self) -> dict:
        """As the audit log keeps it: never an address."""
        return {"opened_from": self.kind, **({"which": self.ref} if self.ref else {}), **({"message": self.words} if self.words else {})}


def _need(operator, area: str) -> None:
    if not operators.opens(operator, area):
        raise Refused(403, "forbidden", f"The role {operator.role} does not open this")


def trust_of(item: Item) -> str:
    """Every kind but Help is written by an account that is signed in."""
    if item.kind == SUPPORT:
        return conversations.trust(item.help)
    return conversations.ACCOUNT if item.author_id is not None else conversations.NOTHING


def source_of(operator, kind: str, ref: str, reason: str) -> Source:
    from ..billing.models import Order
    from ..reviews.services import named
    from ..store.models import PublisherMember, Report

    if kind == CONVERSATION:
        _need(operator, "feedback")
        item = Item.objects.select_related("author", "help").filter(pk=ref).first() if ref.isdecimal() else None
        if item is None:
            raise Refused(404, "no_such_item", "There is no such conversation")
        asked = item.kind == SUPPORT and (item.help.channel != Help.TEAM or item.entries.filter(kind=Entry.COMMENT, staff=False).exists())
        return Source(kind, ref, trust=trust_of(item), user=item.author, email=item.help.email if item.kind == SUPPORT else "", asked=asked)
    if kind == ORDER:
        _need(operator, "orders")
        order = Order.objects.select_related("buyer").filter(public_id=ref).first()
        if order is None:
            raise Refused(404, "no_such_order", "There is no such order")
        return Source(kind, ref, user=order.buyer, email=order.payer_email.lower())
    if kind == REPORT:
        _need(operator, "reports")
        report = Report.objects.filter(pk=ref).first() if ref.isdecimal() else None
        if report is None:
            raise Refused(404, "no_such_report", "There is no such report")
        if report.target_kind == "review":
            review = named(report.target)
            return Source(kind, ref, user=review.author if review is not None else None)
        owner = PublisherMember.objects.filter(role=PublisherMember.OWNER).filter(Q(publisher__apps__app_id=report.target) | Q(publisher__slug=report.target)) \
            .select_related("user").order_by("pk").first()
        return Source(kind, ref, user=owner.user if owner is not None else None)
    if kind in ("", REASON):
        reason = " ".join(reason.split())
        if len(reason) < REASON_CHARS[0]:
            raise Refused(400, "reason_needed", "A person's page is opened from a conversation, an order or a report - or say why you open it")
        return Source(REASON, words=reason[:REASON_CHARS[1]])
    raise Refused(400, "bad_source", "A person's page is opened from one of " + ", ".join(SOURCES))


def person_of(operator, source: Source, account: str = "") -> User:
    """Whose page opens from there: the person the conversation is with, the
    order's buyer, whoever wrote or publishes what was reported. `account`, a
    number or an address, names one where a reason is given in words; beside
    anything else it has to be theirs, or the audit log would name something
    that has nothing to do with them."""
    _need(operator, "people")
    if source.kind == CONVERSATION:
        if source.trust == conversations.NOTHING:
            raise Refused(403, "nobody_known", "Nobody has shown whose account this is. Answer how to go on: sign in, or prove the address on the help page")
        found = source.user if source.trust == conversations.ACCOUNT else account_of(source.email)
        if found is None:
            raise Refused(404, "no_such_account", "There is no account with this address")
    elif source.kind == REASON:
        found = User.objects.filter(pk=account).first() if account.isdecimal() and len(account) < 19 else account_of(account)
    else:
        found = source.user or account_of(source.email)
    if source.kind != REASON and account and found is not None and account not in (str(found.pk), found.email):
        raise Refused(403, "another_account", "This has nothing to do with that account. Say why you open it")
    if found is None or found.state == User.ERASED:
        raise Refused(404, "no_such_account", "There is no such account")
    return found


def refusal(operator, source: Source, subject: User, action: str) -> tuple[str, str] | None:
    """Why this may not be done to this account now, as (code, words); None
    when it may."""
    if not operator.may(ACTIONS[action]):
        return "forbidden", f"The role {operator.role} does not do this"
    if subject.is_staff and action != WRITE and not operator.may("staff.manage"):
        return "operators_account", "This is an operator's account: only an admin helps with it"
    if source.kind == CONVERSATION and source.trust == conversations.ADDRESS and action not in BY_ADDRESS:
        return "address_only", "This person proved an address and was not signed in: that is enough for a lost sign-in, and for nothing else"
    if source.kind == CONVERSATION and source.trust == conversations.NOTHING:
        return "nobody_known", "Nobody has shown whose account this is"
    if action == FACTOR and not source.asked:   # nor one the team began, before they answered in it
        return "ask_them", "Only the person can ask for this: open the account from the conversation in which they wrote to the team"
    return None


def check(operator, source: Source, subject: User, action: str) -> None:
    refused = refusal(operator, source, subject, action)
    if refused is not None:
        raise Refused(403, *refused)


def check_order(source: Source | None, order) -> None:
    """A refund somebody asks for in a conversation is of their own order."""
    from ..billing.services import bought_by

    if source is None or source.kind != CONVERSATION:
        return
    if source.trust == conversations.NOTHING:
        raise Refused(403, "nobody_known", "Nobody has shown whose order this is")
    theirs = bought_by(source.user).filter(pk=order.pk).exists() if source.trust == conversations.ACCOUNT else bool(source.email) and order.payer_email.lower() == source.email
    if not theirs:
        raise Refused(403, "another_buyer", "This order is not of the person in this conversation")


# ------------------------------------------------------------ the page

def opened(operator, source: Source, subject: User) -> None:
    from ..store.services import audit

    audit(operator, "person.open", "account", str(subject.pk), **source.said())


def page(operator, source: Source, subject: User) -> dict:
    """What an operator reads of a person, each block only if its area is open."""
    from ..billing.services import bought_by
    from ..store.models import AuditEntry, PublisherMember

    factor = two_factor.of(subject)
    removal = factor_removal.open_of(subject)
    now = staff.sign_ins(subject)
    out: dict = {
        "id": str(subject.pk), "email": subject.email, "name": subject.name, "shown_name": feedback.shown_name(subject), "since": feedback.iso(subject.date_joined),
        "email_verified": subject.email_verified, "state": subject.state, "erase_after": subject.erase_after.isoformat() if subject.erase_after else "",
        "last_sign_in": feedback.iso(subject.last_login), "operator": subject.is_staff,
        "two_factor": {"on": factor is not None and factor.enabled_at is not None, "since": feedback.iso(factor.enabled_at) if factor is not None else "",
                       "recovery_codes_left": len(factor.recovery) if factor is not None else 0},
        "factor_removal": removal_object(removal, operator) if removal is not None else None,
        "signed_in": {"browsers": len(now["browsers"]), "applications": len(now["applications"]), "services": _services(subject)},
        "source": {"kind": source.kind, "id": source.ref, "trust": source.trust},
        "may": [action for action in ACTIONS if refusal(operator, source, subject, action) is None],
        "storage": _storage(subject),
        "history": [{"at": feedback.iso(entry.created), "by": entry.actor_name, "action": entry.action, "detail": entry.detail}
                    for entry in AuditEntry.objects.filter(target_kind="account", target=str(subject.pk))[:30]],
    }
    if operators.opens(operator, "orders"):
        out["orders"] = [order_row(order) for order in bought_by(subject)[:50]]
    if operators.opens(operator, "feedback"):
        found = [item for item in Item.objects.filter(Q(author=subject) | Q(author=None, help__email=subject.email, help__confirmed_at__isnull=False))
                 .select_related("help").order_by("-updated_at")[:20] if item.author_id is not None or same(item.help.email, subject.email)]
        out["conversations"] = [{"id": item.pk, "kind": item.kind, "title": item.title, "status": item.status, "updated_at": feedback.iso(item.updated_at)} for item in found]
    if operators.opens(operator, "store"):
        out["publishers"] = [{"slug": row.publisher.slug, "name": row.publisher.name, "state": row.publisher.state, "role": row.role}
                             for row in PublisherMember.objects.filter(user=subject).select_related("publisher")]
    return out


def _services(subject) -> int:
    from ..identity import provider

    return len(provider.services_of(subject))


def _storage(subject) -> dict:
    """How much, in how many files, and what was decided; no name of a file."""
    from ..storage import files
    from ..storage import services as storage
    from ..storage.models import StoredContent

    usage, own = files.usage(subject), storage.decided(subject)
    return {"used": usage.used, "limit": usage.limit, "files": StoredContent.objects.filter(user=subject, state=StoredContent.KEPT).count(),
            "stopped": storage.stopped(subject), "own_gigabytes": f"{own.gigabytes:f}" if own is not None and own.gigabytes is not None else "",
            "until": own.until.isoformat() if own is not None and own.until else ""}


def removal_object(row, operator) -> dict:
    return {"email": row.user.email, "yours": row.started_by_id == operator.pk, "id": row.pk, "account": str(row.user_id), "conversation": row.conversation, "again": row.again,
            "asked_by": _name(row.started_by), "asked_at": feedback.iso(row.started_at), "confirmed_by": _name(row.confirmed_by),
            "confirmed_at": feedback.iso(row.confirmed_at), "due_at": feedback.iso(row.due_at), "waits_for": "person" if row.confirmed_at else "operator"}


def _name(user) -> str:
    return user.display_name if user is not None else ""


def order_row(order) -> dict:
    return {"id": order.public_id, "app": order.app.app_id, "name": order.app_name, "amount": f"{order.amount:.2f}", "currency": order.currency, "status": order.status,
            "status_name": order.get_status_display(), "cycle": order.cycle, "email": order.payer_email, "at": feedback.iso(order.paid_at or order.created),
            "receipt_no": order.receipt_no or 0, "refunded": f"{order.refunded:.2f}"}


def report_rows(reports) -> list[dict]:
    rows = list(reports)
    names = report_names(rows)
    return [_report_row(row, names[row.pk]) for row in rows]


def _report_row(report, name: str) -> dict:
    return {"id": report.pk, "about": report.target_kind, "about_name": report.get_target_kind_display(), "target": report.target, "target_name": name, "kind": report.kind, "text": report.text[:200],
            "state": report.state, "state_name": report.get_state_display(), "at": feedback.iso(report.created)}


# ------------------------------------------------------------- the search

def search(operator, text: str) -> dict:
    """What an exact address, order, receipt, licence, transaction, report
    or conversation is - of the areas this operator opens, and nothing that
    is only alike."""
    from ..billing.models import Order
    from ..store.models import Report
    from ..store.services import audit

    text = text.replace("\0", "").strip()
    out: dict = {"people": [], "orders": [], "conversations": [], "reports": []}
    number = int(text) if text.isdecimal() and len(text) <= 15 else None
    if operators.opens(operator, "people") and "@" in text:
        found = account_of(text)
        if found is not None and found.state != User.ERASED:
            out["people"].append({"id": str(found.pk), "email": found.email, "name": found.name, "state": found.state})
        audit(operator, "person.search", "account", str(found.pk) if found is not None else "none")
    if operators.opens(operator, "orders"):
        which = (Q(payer_email__iexact=text) | Q(buyer__email__iexact=text) if "@" in text
                 else Q(receipt_no=number) | Q(payments__receipt_no=number) if number is not None
                 else Q(public_id=text.lower()) | Q(licence_id=text) | Q(provider_transaction=text) | Q(payments__provider_transaction=text))
        orders = Order.objects.select_related("app", "buyer").filter(which).distinct().order_by("-pk")[:50] if text else []
        out["orders"] = [order_row(order) for order in orders if "@" not in text or same(order.payer_email, text) or (order.buyer is not None and same(order.buyer.email, text))]
    if operators.opens(operator, "feedback"):
        items = (Item.objects.filter(pk=number) if number is not None else Item.objects.filter(Q(help__email=text.lower()) | Q(author__email=text.lower(), kind=SUPPORT))
                 if "@" in text and operators.opens(operator, "people") else Item.objects.none())
        out["conversations"] = [{"id": item.pk, "kind": item.kind, "title": item.title, "status": item.status, "updated_at": feedback.iso(item.updated_at)}
                                for item in items.select_related("help", "author").order_by("-updated_at")[:20]
                                if "@" not in text or same(item.author.email if item.author_id is not None else item.help.email, text)]
    if operators.opens(operator, "reports") and text:
        reports = Report.objects.filter(Q(public_id=text) | Q(pk=number) if number is not None else Q(public_id=text) | Q(target=text))
        out["reports"] = report_rows(reports[:20])
    return out
