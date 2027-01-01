"""The operator's hold on one account's storage (/operator/storage/accounts/):
who keeps how much, an amount for one account, and an account that may store
nothing new.

- **An amount for one account takes the place of the free amount**, more or
  less than everybody has, for good or until a day. What the account pays for
  stands beside it: its limit is the larger of the two, so that nobody loses
  what they bought.
- **A stopped account stores nothing new** and buys no storage. What it keeps
  stays, and can be fetched, moved and deleted. The person is told why.
- **Nothing is deleted here**, whatever the limit becomes.
- **What the staff sees** is how much an account keeps and in how many files;
  no name of a file.
- Every change is in the audit log, with its reason.
"""

from __future__ import annotations

import logging
from decimal import Decimal

from django.conf import settings
from django.core.mail import EmailMessage
from django.db import transaction
from django.db.models import BooleanField, Case, Count, DecimalField, F, FloatField, IntegerField, OuterRef, Q, QuerySet, Subquery, Sum, Value, When
from django.db.models.functions import Cast, Coalesce, Greatest
from django.template.loader import render_to_string
from django.utils import timezone

from ..accounts.models import User
from ..billing.models import Order
from ..feedback import conversations
from ..identity import hosts
from ..store.models import AuditEntry
from ..store.services import audit
from . import files, services
from .models import GIGABYTE, AccountStorage, StoragePurchase, StoredContent
from .services import Refused

log = logging.getLogger(__name__)

NEARLY = 0.9   # of the limit
SHOWN = [("", "With storage"), ("nearly", "Nearly full"), ("over", "Over their limit"), ("own", "An amount of their own"), ("stopped", "Stopped")]


# ------------------------------------------------------------ who keeps what

def overview(show: str = "", search: str = "") -> QuerySet[User]:
    """The accounts, who keeps the most first, each with `used` and `limit`
    in bytes, `kept`, its files, and `paid`, `base` and `has_own`, where the
    limit comes from. The limit is services.limit_gigabytes said in SQL, so
    that who is over it can be asked of all accounts at once.

    `show` is one of SHOWN. With a `search` every account is looked at whose
    address has it, also one that keeps nothing yet."""
    today = timezone.localdate()
    contents = StoredContent.objects.filter(user=OuterRef("pk")).order_by().values("user")
    paid = StoragePurchase.objects.filter(order__buyer=OuterRef("pk"), order__status=Order.PAID, order__revoked_at__isnull=True,
                                          order__valid_until__gte=today).order_by("-gigabytes").values("gigabytes")[:1]
    own = Q(own_storage__gigabytes__isnull=False) & (Q(own_storage__until__isnull=True) | Q(own_storage__until__gte=today))
    found = User.objects.filter(erased_at__isnull=True).select_related("own_storage").annotate(
        used=Cast(Coalesce(Subquery(contents.filter(state__in=StoredContent.COUNTED).annotate(all=Sum("size")).values("all"),
                                    output_field=DecimalField(max_digits=30, decimal_places=0)), Value(Decimal(0))), FloatField()),
        kept=Coalesce(Subquery(contents.filter(state=StoredContent.KEPT).annotate(all=Count("pk")).values("all"), output_field=IntegerField()), 0),
        paid=Cast(Coalesce(Subquery(paid, output_field=IntegerField()), 0), FloatField()),
        has_own=Case(When(own, then=Value(True)), default=Value(False), output_field=BooleanField()),
        base=Case(When(own, then=Cast("own_storage__gigabytes", FloatField())), default=Value(float(services.free_gigabytes())), output_field=FloatField()),
    ).annotate(limit=Greatest("base", "paid") * Value(float(GIGABYTE)))
    if search:
        found = found.filter(email__icontains=search)
    elif not show:
        found = found.filter(Q(used__gt=0) | Q(paid__gt=0) | Q(own_storage__isnull=False))
    if show == "nearly":
        found = found.filter(used__gt=0, used__gte=F("limit") * NEARLY, used__lte=F("limit"))
    elif show == "over":
        found = found.filter(used__gt=F("limit"))
    elif show == "own":
        found = found.filter(own)
    elif show == "stopped":
        found = found.filter(own_storage__stopped__isnull=False)
    return found.order_by("-used", "email")


def history(user) -> QuerySet[AuditEntry]:
    return AuditEntry.objects.filter(target_kind="account", target=str(user.pk), action__startswith="storage.account.")


# --------------------------------------------------------- one account's amount

def _reason(text: str) -> str:
    text = " ".join(text.split())
    if not text:
        raise Refused("Say why: it stands in the audit log.")
    if len(text) > 200:
        raise Refused("The reason has at most 200 letters.")
    return text


@transaction.atomic
def set_amount(user, gigabytes: str, until: str, why: str, actor) -> AccountStorage:
    """This much without paying, for this account, for good or up to and
    including the day `until` ("2027-12-31")."""
    amount = services.gigabytes_of(gigabytes, "The amount")
    if amount != amount.quantize(Decimal("0.01")):
        raise Refused("The amount has at most two decimals.")
    last = services.day_of(until, "last day")
    if last is not None and last < timezone.localdate():
        raise Refused("The last day has passed already.")
    why, user = _reason(why), _open(user)
    row, _ = AccountStorage.objects.update_or_create(user=user, defaults={"gigabytes": amount, "until": last})
    audit(actor, "storage.account.amount", "account", str(user.pk), gigabytes=f"{amount:f}", until=last.isoformat() if last else "", message=why)
    return row


@transaction.atomic
def clear_amount(user, why: str, actor) -> None:
    """What everybody has again."""
    why, user = _reason(why), _open(user)
    row = AccountStorage.objects.filter(user=user, gigabytes__isnull=False).first()
    if row is None:
        raise Refused("This account has no amount of its own.")
    row.gigabytes = row.until = None
    _keep(row)
    audit(actor, "storage.account.no_amount", "account", str(user.pk), message=why)


# ------------------------------------------------------- nothing new, for now

@transaction.atomic
def stop(user, why: str, actor) -> None:
    """From now on this account stores nothing new; what is on its way does
    not arrive any more."""
    why, user = _reason(why), _open(user)
    row, _ = AccountStorage.objects.get_or_create(user=user)
    if row.stopped:
        raise Refused("This account is stopped already.")
    row.stopped, row.because = timezone.now(), why
    row.save(update_fields=["stopped", "because"])
    files.end_uploads(user)
    audit(actor, "storage.account.stop", "account", str(user.pk), message=why)
    _tell(user, "your cloud storage takes no new files", because=why, stopped=True, answer=_conversation(user, why, actor))


@transaction.atomic
def allow(user, why: str, actor) -> None:
    why, user = _reason(why), _open(user)
    row = AccountStorage.objects.filter(user=user, stopped__isnull=False).first()
    if row is None:
        raise Refused("This account is not stopped.")
    row.stopped, row.because = None, ""
    _keep(row)
    audit(actor, "storage.account.allow", "account", str(user.pk), message=why)
    _tell(user, "your cloud storage takes new files again", stopped=False)


def _open(user) -> User:
    """The account, locked as an upload locks it: one that is being begun is
    over before the change, or finds it."""
    user = files._lock(user)
    if user.state == user.ERASED:
        raise Refused("This account is erased.")
    return user


def _keep(row: AccountStorage) -> None:
    """The row, or none when it says nothing any more."""
    if row.gigabytes is None and row.stopped is None:
        row.delete()
    else:
        row.save()


def _conversation(user, why: str, actor) -> str:
    """The decision as a conversation of the person's with the team, where
    they can answer it (feedback/conversations.py): its address."""
    item = conversations.begin_by_team(
        who={"id": str(actor.pk), "name": actor.shown_to_people or hosts.brand()}, author=user, about="decision:storage", mailed=False, title="Your cloud storage takes no new files",
        body=f"From now on your account stores nothing new.\n\nThe reason: {why}\n\nNothing is deleted: you can fetch, move and delete every file you keep. "
             "If you think this is a mistake, or have a question, answer here.")
    return conversations.link(item.help)


def _tell(user, subject: str, **context) -> None:
    """The mail about what happened, once it did. If it cannot be sent, it
    still happened, and the storage page says so too."""
    def send() -> None:
        try:
            body = render_to_string("mail/storage_stopped.txt", {"user": user, "brand": hosts.brand(), "page": hosts.store_address("storage:home"), "support": settings.SUPPORT_EMAIL, **context})
            EmailMessage(f"{hosts.brand()}: {subject}", body, None, [user.email], reply_to=[settings.SUPPORT_EMAIL]).send()
        except Exception:   # noqa: BLE001 - the mail server, whatever it says
            log.exception("The mail about the cloud storage could not be sent to account %s", user.pk)
    transaction.on_commit(send)
