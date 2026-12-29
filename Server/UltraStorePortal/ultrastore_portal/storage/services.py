"""How much cloud storage an account has: a free amount for everybody, and
more for whoever pays for an offer by the month or the year.

- **The variables are the operator's** (/operator/storage/): the free
  amount, the currency, and the offers - a size with a name, its price a
  month, its price a year, or both. The first offers come with the portal
  (migrations/0006_first_offers.py) and are the operator's to change.
- **An offer can have a first and a last day** it is sold on. So a new price
  is prepared before its day: the offer there is gets a last day, and one of
  the same size begins after it. On one day a size is offered once.
- **What was bought stays as it was bought.** A change of an offer, its end
  and its last day are for new buyers: a subscription keeps its size, its
  name and its price until its buyer ends it.
- **An offer is the whole amount**, not a top-up: 100 GB are 100 GB, the
  free ones included. A person's limit is the free amount or the largest
  amount that is paid for, whichever is more.
- **The operator can decide for one account** (accounts.py): an amount of
  its own in the place of the free one, or that it stores nothing new.
- **Buying is an order like any other** (billing/services.py): the same
  provider, reports, receipts, tax invoices, renewals and refunds. Every
  storage order names one row of the App table (`listing`), of a kind of
  its own that no list, no catalog and no other checkout carries.
- **Another size is another subscription.** The one before is not renewed
  any more once the new one is paid; what was paid for it stays paid until
  its period ends.
- **A limit that shrinks deletes nothing.** New files are refused until
  there is room for them (files.py).
- **ChatCube's large files** go through the sender's storage (sharing.py);
  how large one may be is a variable of the operator's too - one for the
  accounts that pay for storage, one for those that do not.

What an account keeps, and the limit made binding, is files.py; the storage
behind it objects.py; what it all earns and costs economics.py.

Version: 0.7.0 - an offer has a first and a last day, can change its size and be deleted
Version: 0.6.0 - what the payment provider keeps of a payment
Version: 0.5.0 - the offers have names, and the first ones are there
Version: 0.4.0 - an amount for one account; an account that is stopped
Version: 0.3.0 - how large a file ChatCube sends through the cloud
Version: 0.2.0 - nothing is offered while there is no storage behind it
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import logging
import re
from decimal import Decimal

from django.db import transaction
from django.db.models import Q
from django.utils import timezone

from ..billing import services as billing
from ..billing.models import Order
from ..store import constants
from ..store.models import App, Publisher, Setting
from ..store.services import audit
from . import objects
from .models import GIGABYTE, MAX_GIGABYTES, RENEWED, AccountStorage, StoragePlan, StoragePurchase

log = logging.getLogger(__name__)

# What the operator can change beside the offers; kept as rows of the
# portal's own settings under "storage.<name>".
DEFAULTS = {
    "free_gb": "5",      # what every account has without paying
    "currency": "EUR",   # of every offer
    # The largest file ChatCube sends through its owner's storage, in
    # megabytes (of 1024 kilobytes); 0: none does, and it sends what goes
    # without a storage (64 MB). Paying for storage is what brings it
    # (decided 2026-12-24); the free amount can bring it too.
    "chatcube_paid_mb": "2048",
    "chatcube_free_mb": "0",
    # What the payment provider keeps of a payment, for UltraCloud Admin's
    # figures (economics.py): percent of it, and an amount of `currency`.
    "payment_percent": "0",
    "payment_fixed": "0",
}
MAX_CHAT_MEGABYTES = 4 * 1024   # an object of the storage has less than 5 GB
LISTING_ID = "eu.ultraos.cloud-storage"
PUBLISHER_SLUG = "ultraos-cloud"


class Refused(Exception):
    """A change that cannot be made; the message is for the person."""


# ------------------------------------------------------------ the variables

def setting(name: str) -> str:
    row = Setting.objects.filter(key="storage." + name).first()
    return row.value if row and row.value != "" else DEFAULTS[name]


def set_setting(name: str, value: str, actor) -> None:
    value = value.strip()
    if name == "free_gb":
        value = f"{gigabytes_of(value, 'The free amount'):f}"
    elif name == "currency":
        value = value.upper()
        if not re.fullmatch("[A-Z]{3}", value):
            raise Refused("A currency is its three letters, such as EUR.")
    elif name in ("chatcube_paid_mb", "chatcube_free_mb"):
        if not re.fullmatch("[0-9]{1,5}", value) or int(value) > MAX_CHAT_MEGABYTES:
            raise Refused(f"The largest file in ChatCube is a whole number of megabytes from 0 (none) to {MAX_CHAT_MEGABYTES}.")
        value = str(int(value))
    elif name in ("payment_percent", "payment_fixed"):
        amount = billing.parse_money(value.replace(",", "."))
        if amount is None or not 0 <= amount <= 100 or amount != amount.quantize(Decimal("0.001")):
            raise Refused("What the payment provider keeps is a number from 0 to 100, with at most three digits after the point.")
        value = f"{amount:f}"
    else:
        raise Refused(f"There is no setting {name}.")
    Setting.objects.update_or_create(key="storage." + name, defaults={"value": value})
    audit(actor, "storage.setting", "storage", name, value=value)


def gigabytes_of(text: str, what: str) -> Decimal:
    """An amount of storage as the operator writes it: 5, or 2,5."""
    amount = billing.parse_money(text.replace(",", "."))
    if amount is None or not 0 <= amount <= MAX_GIGABYTES:
        raise Refused(f"{what} is a number of gigabytes from 0 to {MAX_GIGABYTES}.")
    return amount


def free_gigabytes() -> Decimal:
    return Decimal(setting("free_gb"))


def to_bytes(gigabytes) -> int:
    return int(Decimal(gigabytes) * GIGABYTE)


def _price(text: str) -> Decimal | None:
    text = text.strip().replace(",", ".")
    if not text:
        return None
    value = billing.parse_money(text)
    if value is None or not Decimal("0.01") <= value < 100000 or value != value.quantize(Decimal("0.01")):
        raise Refused("A price is an amount of money, such as 4.99.")
    return value


def day_of(text: str, what: str) -> dt.date | None:
    """A day as it is written in a form, 2027-01-31; None for an empty one."""
    text = text.strip()
    if not text:
        return None
    try:
        if re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}", text):
            return dt.date.fromisoformat(text)
    except ValueError:
        pass
    raise Refused(f"Give the {what} as YYYY-MM-DD, or leave it empty.")


def _days(plan: StoragePlan) -> str:
    """When an offer is sold, in a sentence."""
    words = [word for word in (plan.starts and f"from {plan.starts}", plan.ends and f"up to {plan.ends}") if word]
    return " ".join(words) or "without an end"


@transaction.atomic
def save_plan(gigabytes: str, title: str, monthly: str, yearly: str, active: bool, actor, *, starts: str = "", ends: str = "",
              plan: StoragePlan | None = None) -> StoragePlan:
    """A new offer, or everything of this one (`plan`) as it is from now on."""
    if not re.fullmatch("[0-9]{1,7}", gigabytes.strip()) or not 1 <= int(gigabytes) <= MAX_GIGABYTES:
        raise Refused(f"An offer's size is a whole number of gigabytes from 1 to {MAX_GIGABYTES}.")
    title = " ".join(title.split())
    if len(title) > 40:
        raise Refused("An offer's name has at most 40 characters.")
    prices = {"monthly": _price(monthly), "yearly": _price(yearly)}
    if active and not any(prices.values()):
        raise Refused("An offer needs a price a month, a price a year, or both.")
    first, last = day_of(starts, "first day"), day_of(ends, "last day")
    if first and last and last < first:
        raise Refused("The last day is before the first.")
    others = list(StoragePlan.objects.select_for_update())   # none of them is changed while this one is compared with them
    size, new = int(gigabytes), plan is None
    plan = plan or StoragePlan()
    if active:
        for other in others:
            if other.pk != plan.pk and other.active and other.gigabytes == size and (other.starts or dt.date.min) <= (last or dt.date.max) and (first or dt.date.min) <= (other.ends or dt.date.max):
                raise Refused(f"{other.name} is offered {_days(other)}: on one day a size is offered once. Give it a last day before this one begins, or switch it off.")
    plan.gigabytes, plan.title, plan.monthly, plan.yearly, plan.active, plan.starts, plan.ends = size, title, prices["monthly"], prices["yearly"], active, first, last
    plan.save()
    audit(actor, "storage.plan", "storage", str(plan.gigabytes), plan=plan.pk, new=new, title=title, active=active,
          **{name: str(value or "") for name, value in (*prices.items(), ("starts", first), ("ends", last))})
    return plan


@transaction.atomic
def delete_plan(plan: StoragePlan, actor) -> None:
    """An offer that nobody ever bought, gone. One that was bought is part
    of the books: it ends, or is switched off."""
    StoragePlan.objects.select_for_update().get(pk=plan.pk)
    if plan.purchases.exists():
        raise Refused(f"{plan.name} was bought, so it stays in the books. Give it a last day, or switch it off.")
    audit(actor, "storage.plan.delete", "storage", str(plan.gigabytes), plan=plan.pk, title=plan.title)
    plan.delete()


def offers(user=None) -> list[StoragePlan]:
    """What can be bought now: the offers that hold more than everybody
    has - and than this account has without paying - once there is a
    storage to keep it in. None for an account that is stopped."""
    if not billing.selling() or not objects.connected() or stopped(user):
        return []
    free = max(free_gigabytes(), base_gigabytes(user))
    return [plan for plan in StoragePlan.sold_on(timezone.localdate()) if plan.gigabytes > free]


# ------------------------------------------------------- what a person has

def purchases(user) -> list[StoragePurchase]:
    """What this account paid for and still has, the largest first - and a
    subscription that ran out with no word of its end from the provider: it
    gives nothing any more, but it is still the buyer's to cancel."""
    return list(StoragePurchase.objects.select_related("order").filter(
        Q(order__valid_until__gte=timezone.localdate()) | Q(order__subscription_status__in=RENEWED),
        order__buyer=user, order__status=Order.PAID, order__revoked_at__isnull=True,
    ).order_by("-gigabytes", "-order__valid_until"))


def decided(user) -> AccountStorage | None:
    """What the operator decided for this account, None for most."""
    return AccountStorage.objects.filter(user_id=user.pk).first() if user is not None and user.pk else None


def stopped(user) -> str:
    """Why this account stores nothing new; empty for one that does."""
    row = decided(user)
    return row.because if row is not None and row.stopped else ""


def base_gigabytes(user) -> Decimal:
    """What this account has without paying: what everybody has, or the
    amount the operator gave it."""
    row = decided(user)
    own = row.amount if row is not None else None
    return free_gigabytes() if own is None else own


def limit_gigabytes(user, paid: list[StoragePurchase]) -> Decimal:
    """An account's limit: what it has without paying, or the largest amount
    of what it paid for (`purchases`). accounts.overview says it in SQL."""
    return max([base_gigabytes(user), *(Decimal(p.gigabytes) for p in paid if p.lasts)])


def chat_file_bytes(paid: list[StoragePurchase]) -> int:
    """The largest file ChatCube may send through this account's storage,
    from what the account paid for (`purchases`); 0: none. Paying never
    gives less than the free amount does."""
    return paid_chat_file_bytes() if any(p.lasts for p in paid) else int(setting("chatcube_free_mb")) * 1024 ** 2


def paid_chat_file_bytes() -> int:
    return max(int(setting("chatcube_free_mb")), int(setting("chatcube_paid_mb"))) * 1024 ** 2


# ------------------------------------------------------------------ buying

def _unused(model, field: str, wanted: str) -> str:
    """`wanted`, or it with a number when somebody else has it."""
    name, number = wanted, 1
    while model.objects.filter(**{field: name}).exists():
        number += 1
        name = f"{wanted}-{number}"
    return name


@transaction.atomic
def listing() -> App:
    """The one row every storage order names, made for the first of them,
    with a publisher that has no members: the store sells it itself."""
    row = App.objects.filter(kind=constants.STORAGE).order_by("pk").first()
    if row is None:
        publisher = Publisher.objects.create(slug=_unused(Publisher, "slug", PUBLISHER_SLUG), name="ULTRA OS Cloud", state=Publisher.APPROVED)
        row = App.objects.create(app_id=_unused(App, "app_id", LISTING_ID), publisher=publisher, kind=constants.STORAGE, name="Cloud storage",
                                 visibility="hidden")
    return row


def buy(user, plan: StoragePlan, pricing: str, *, country: str = "") -> Order:
    """An order for this offer, by the month or by the year ("monthly",
    "yearly"): the account's, whose limit it raises once it is paid."""
    if why := stopped(user):
        raise Refused(f"This account stores nothing new at the moment, so it cannot buy storage: {why}")
    price = plan.price(pricing)
    if price is None or plan not in offers(user):
        raise Refused("This is not offered.")
    if user.state == user.DELETING:
        raise Refused("This account is being deleted. Keep the account first, then buy storage for it.")
    cycle = billing.CYCLES[pricing]
    if any(p.lasts and p.renews and p.gigabytes == plan.gigabytes and p.order.cycle == cycle for p in purchases(user)):
        raise Refused(f"You have {plan.name} already, and it is renewed every {cycle}.")
    with transaction.atomic():
        order = billing.open_order(listing(), name=f"Cloud storage {plan.name}", unit=price, currency=setting("currency"), cycle=cycle,
                                   source="web", email=user.email, country=country, buyer=user)
        StoragePurchase.objects.create(order=order, plan=plan, gigabytes=plan.gigabytes, title=plan.title)
    return order


def order_paid(order: Order) -> None:
    """A storage order was paid (billing/services.py): the subscription it
    replaces is not renewed any more. After the commit, because it asks the
    payment provider, which must not undo a payment."""
    if order.buyer_id is None:   # the account's row is gone: nobody's other orders are this one's
        return
    transaction.on_commit(lambda: end_renewals(
        Order.objects.filter(buyer_id=order.buyer_id, app__kind=constants.STORAGE, paid_at__lt=order.paid_at), f"replaced by order {order.public_id}"))


def end_renewals(orders, because: str) -> int:
    """These storage subscriptions, not renewed any more; what is paid
    stays paid. One the provider will not end is noted on its order, and
    its buyer's storage page goes on showing it with the way to cancel it.
    How many are still renewed."""
    left = 0
    for order in orders.filter(subscription_status__in=RENEWED):
        try:
            billing.cancel_subscription(order, because=because)
        except billing.BillingError as refused:
            left += 1
            log.warning("Storage order %s goes on being renewed: %s", order.public_id, refused)
            order.note(f"to be cancelled by hand ({because}): {refused.description}")
            order.save(update_fields=["notes"])
    return left


# ------------------------------------------------- the account that leaves

def renewed_for(user):
    """The account's storage orders that are paid again when their period ends."""
    return Order.objects.filter(buyer=user, app__kind=constants.STORAGE, subscription_status__in=RENEWED)
