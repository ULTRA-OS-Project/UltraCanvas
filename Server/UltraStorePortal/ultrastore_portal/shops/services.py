"""What the shops do: the basket in the session, the checkout of several
sellers in one payment, what follows a paid order (stock, counts, the
delivery), reviews and quote requests, publishing a product - which the
operator looks at first (publish, decide).

Version: 0.4.0 - a new product of a merchant whose months to get verified are over waits for that
Version: 0.3.0 - a new product waits for the operator (publish, decide, the switch)
Version: 0.2.0 - a new product waits for the operator (publish, decide, waiting), and the switch for it
"""

from __future__ import annotations

from decimal import Decimal

from django.conf import settings
from django.db import transaction
from django.db.models import F
from django.utils import timezone

from ..billing import services as billing
from ..billing.models import Order
from ..store import verification
from ..store.models import Setting
from ..store.services import audit, notify
from . import constants
from .models import Basket, BasketLine, Checkout, Delivery, Product, QuoteRequest, Review
from . import progress, selling

SESSION_KEY = "basket"


class ShopError(Exception):
    def __init__(self, description: str) -> None:
        super().__init__(description)
        self.description = description


# ------------------------------------------------------------------- basket

def basket_of(request, create: bool = False) -> Basket | None:
    key = request.session.get(SESSION_KEY)
    basket = Basket.objects.filter(key=key).first() if key else None
    if basket is None and create:
        basket = Basket.objects.create(user=request.user if request.user.is_authenticated else None)
        request.session[SESSION_KEY] = basket.key
    return basket


def basket_count(request) -> int:
    basket = basket_of(request)
    return basket.count if basket else 0


def add_to_basket(request, product: Product, quantity: int = 1) -> BasketLine:
    if not product.live or not product.app.price or product.app.is_free:
        raise ShopError("This is not for sale.")
    if product.kind == "offer":
        quantity = max(quantity, product.min_order)
    basket = basket_of(request, create=True)
    line, created = BasketLine.objects.get_or_create(basket=basket, product=product, defaults={"quantity": quantity})
    if not created:
        line.quantity = quantity if line.saved else line.quantity + quantity
        line.saved = False
    if product.kind == "goods" and line.quantity > product.stock:
        if product.stock == 0:
            raise ShopError(f"{product.app.name} is sold out.")
        line.quantity = product.stock
    line.save()
    basket.save(update_fields=["updated"])
    return line


def set_quantity(line: BasketLine, quantity: int) -> None:
    if quantity < 1:
        line.delete()
        return
    product = line.product
    if product.kind == "goods":
        quantity = min(quantity, product.stock)
    if product.kind == "offer":
        quantity = max(quantity, product.min_order)
    line.quantity = quantity
    line.save(update_fields=["quantity"])


# ----------------------------------------------------------------- checkout

@transaction.atomic
def start_checkout(request, basket: Basket, *, email: str, country: str = "", name: str = "", street: str = "", postcode: str = "",
                   city: str = "", language: str = "", promote: dict | None = None, refs: dict | None = None, via: str = "") -> Checkout:
    """The basket becomes orders - one per line, each seller's delivery on
    the first of their lines - paid with one transaction. `refs` are the
    affiliates' links to the products by their ids, `via` the last link of
    all: each line is one sale to an affiliate (affiliates/services.py)."""
    groups = basket.groups()
    if not groups:
        raise ShopError("The basket is empty.")
    currencies = {g["currency"] for g in groups}
    if len(currencies) > 1:
        raise ShopError("The basket holds products in different currencies: pay them separately.")
    if any(l.product.kind == "goods" for g in groups for l in g["lines"]) and not (name and street and postcode and city and country):
        raise ShopError("Goods need a delivery address: name, street, postcode, city and country.")
    checkout = Checkout.objects.create(total=basket.total(), currency=currencies.pop().upper(), payer_email=email, country=country,
                                       name=name, street=street, postcode=postcode, city=city,
                                       buyer=request.user if request.user.is_authenticated else None)
    for group in groups:
        delivery = group["delivery"]
        for line in group["lines"]:
            try:
                billing.create_order(line.product.app.app_id, source="web", email=email, country=country, language=language,
                                     quantity=line.quantity, delivery=delivery, checkout=checkout, buyer=request.user,
                                     promote=(promote or {}).get(line.product.app.app_id, ""),
                                     ref=(refs or {}).get(line.product.app.app_id, ""), via=via)
            except billing.BillingError as refused:
                raise ShopError(f"{line.product.app.name}: {refused.description}") from refused
            delivery = Decimal("0")
    basket.lines.filter(saved=False).delete()
    request.session.setdefault("orders", {})
    for order in checkout.orders.all():
        request.session["orders"][order.public_id] = order.secret
    request.session["checkouts"] = {**request.session.get("checkouts", {}), checkout.public_id: checkout.secret}
    request.session.modified = True
    audit(None, "checkout.open", "checkout", checkout.public_id, orders=checkout.orders.count(), total=str(checkout.total), currency=checkout.currency)
    return checkout


def order_paid(order: Order) -> None:
    """After a product's order is paid: the count, the stock, the delivery
    of goods from the checkout's address, and the mail to their seller."""
    product = Product.objects.select_for_update().get(app=order.app)
    product.sold += order.quantity
    if product.kind == "goods":
        product.stock = max(0, product.stock - order.quantity)
        checkout = order.checkout
        if not hasattr(order, "delivery"):   # bought outside the basket, nobody was asked for an address: the parcel is marked all the same
            to = {name: getattr(checkout, name) for name in ("name", "street", "postcode", "city", "country")} if checkout is not None else {}
            Delivery.objects.create(order=order, **to)
        transaction.on_commit(lambda: selling.sold(order))
    product.save(update_fields=["sold", "stock"])


# ------------------------------------------------------------------ reviews

def may_review(order: Order) -> bool:
    """A paid order of a product, delivered if goods, not reviewed yet."""
    if not order.is_paid or not order.is_product or hasattr(order, "review"):
        return False
    if order.app.kind == "goods":
        delivery = getattr(order, "delivery", None)
        return delivery is not None and delivery.state == "delivered"
    return True


def write_review(order: Order, *, rating: int, title: str = "", text: str = "", name: str = "", finished: bool = False) -> Review:
    if not may_review(order):
        raise ShopError("This order cannot be reviewed.")
    review = Review.objects.create(product=order.app.product, order=order, rating=rating, title=title[:120], text=text[:4000], name=name[:60],
                                   finished=finished)
    review.product.recount()
    return review


def reply_to(review: Review, text: str) -> Review:
    review.reply = text[:2000]
    review.replied_at = timezone.now()
    review.save(update_fields=["reply", "replied_at"])
    return review


# ----------------------------------------------------------------- delivery

def _moved(delivery: Delivery, news: str = "") -> Delivery:
    """Saved, and the affiliate's commission told: its days count from the
    delivery. `news` is what the buyer hears of it."""
    from ..affiliates import services as affiliates   # built upon the billing, as this is

    if news:
        progress.happened(delivery, news)
    delivery.save()
    affiliates.delivery_moved(delivery.order)
    return delivery


def _lock(delivery: Delivery) -> None:
    """Its state as it is now, held until the step is written: a button
    pressed twice is one step, and one mail."""
    delivery.state = Delivery.objects.select_for_update().values_list("state", flat=True).get(pk=delivery.pk)


@transaction.atomic
def ship(delivery: Delivery, carrier: str = "", tracking: str = "", link: str = "") -> Delivery:
    _lock(delivery)
    if delivery.state != "preparing":
        raise ShopError("This parcel was sent already.")
    if delivery.cancelled:
        raise ShopError("The buyer has the money back: do not send this parcel.")
    _follow(delivery, carrier, tracking, link)
    delivery.state = "shipped"
    delivery.shipped_at = timezone.now()
    return _moved(delivery, progress.SHIPPED)


def _follow(delivery: Delivery, carrier: str, tracking: str, link: str) -> bool:
    """How the parcel is followed, as the seller says; whether that changed."""
    try:
        link = progress.tracking_link(link)
    except ValueError as wrong:
        raise ShopError(f"{wrong}.") from None
    said = carrier.strip()[:60], tracking.strip()[:80], link
    changed = said != (delivery.carrier, delivery.tracking, delivery.tracking_url)
    delivery.carrier, delivery.tracking, delivery.tracking_url = said
    return changed


@transaction.atomic
def track(delivery: Delivery, carrier: str = "", tracking: str = "", link: str = "") -> bool:
    """The tracking of a parcel that is on its way, added or put right. The
    buyer hears of it when there is something to follow it by."""
    _lock(delivery)
    if delivery.state != "shipped":
        raise ShopError("Only a parcel on its way has a tracking to change.")
    if not _follow(delivery, carrier, tracking, link):
        return False
    _moved(delivery, progress.TRACKING if delivery.tracking or delivery.tracking_url else "")
    return True


@transaction.atomic
def delivered(delivery: Delivery) -> Delivery:
    """Once, and it stands: the buyer's days to send it back and the days an
    affiliate's commission waits count from it."""
    _lock(delivery)
    if delivery.state not in ("preparing", "shipped"):
        raise ShopError("This parcel was marked delivered already.")
    if delivery.cancelled:
        raise ShopError("The buyer has the money back: this parcel was not to be sent.")
    delivery.state = "delivered"
    delivery.delivered_at = timezone.now()
    return _moved(delivery, progress.DELIVERED)


@transaction.atomic
def request_return(delivery: Delivery, reason: str) -> Delivery:
    if not delivery.may_return:
        raise ShopError("This order cannot be returned any more.")
    delivery.return_requested_at = timezone.now()
    delivery.return_reason = reason[:300]
    return _moved(delivery)


def returned(delivery: Delivery, actor) -> Delivery:
    """The seller has the goods back: the order is refunded in full."""
    delivery.state = "returned"
    delivery.returned_at = timezone.now()
    delivery.save()
    order = delivery.order
    if order.is_paid and order.refunded < order.amount:
        billing.refund(order, actor, note="returned")
        order.refresh_from_db()
    progress.happened(delivery, progress.RETURNED)   # with the money on its way: a refund that is refused is no news yet
    delivery.save(update_fields=["news_at"])
    return delivery


# ------------------------------------------------------------ quote requests

def ask_quote(product: Product, *, name: str, email: str, quantity: int, company: str = "", message: str = "") -> QuoteRequest:
    if product.kind != "offer":
        raise ShopError("Only a trade offer takes quote requests.")
    return QuoteRequest.objects.create(product=product, name=name[:120], company=company[:160], email=email, quantity=max(1, quantity),
                                       message=message[:2000])


def answer_quote(quote: QuoteRequest, text: str) -> QuoteRequest:
    quote.answer = text[:4000]
    quote.answered_at = timezone.now()
    quote.save(update_fields=["answer", "answered_at"])
    return quote


# ---------------------------------------------------------------- publishing

def problems_of(product: Product) -> list[str]:
    """What keeps a product from being published."""
    app = product.app
    out = []
    if not app.summary:
        out.append("a one-line summary")
    if not app.description:
        out.append("a description")
    if not app.icon:
        out.append("a cover picture")
    if not product.genre:
        out.append(f"a {constants.GENRE_LABEL[product.shop].lower()}")
    if not app.is_free and not app.price:
        out.append("a price, or free")
    if product.is_media and not product.has_tracks and not product.file:
        out.append("the file the buyer gets")
    if product.has_tracks and not product.tracks.exists():
        out.append("at least one track or episode")
    if product.kind == "goods" and product.stock == 0:
        out.append("stock above zero")
    return out


REVIEW_SETTING = "shops.review"


def review_on() -> bool:
    """Whether a new product waits for the operator before it is in the
    shop. The operator's own switch, on the review queue; on unless it was
    switched off."""
    row = Setting.objects.filter(key=REVIEW_SETTING).first()
    return row is None or row.value != "0"


def set_review(on: bool, actor) -> None:
    Setting.objects.update_or_create(key=REVIEW_SETTING, defaults={"value": "1" if on else "0"})
    audit(actor, "product.review", "setting", REVIEW_SETTING, on=on)


def waiting():
    """The products the operator has still to look at, the longest waiting
    first. One the operator suspended meanwhile is decided."""
    return Product.objects.filter(submitted_at__isnull=False, app__suspended=False).select_related("app__publisher").order_by("submitted_at", "id")


def publish(product: Product, actor) -> list[str]:
    """The merchant's *Publish*: what the product still needs, or [] and
    it is in the shop - or, the first time, on the operator's list and in
    the shop as soon as they release it."""
    problems = problems_of(product)
    if product.confirmed_at is None and verification.overdue(product.app.publisher):
        problems.append("a merchant that is verified (Verification, in the menu)")
    if problems:
        return problems
    if product.confirmed_at is None and review_on():
        if product.submitted_at is None:
            product.submitted_at, product.review_message = timezone.now(), ""
            product.save(update_fields=["submitted_at", "review_message"])
            audit(actor, "product.submit", "app", product.app.app_id, shop=product.shop)
        return []
    _go_live(product, actor)
    return []


RELEASE, ASK = "release", "change"


@transaction.atomic
def decide(product: Product, actor, action: str, message: str = "", version: str = "") -> Product:
    """The operator's decision on a product that waits. `version` is what
    was on the page they decided from."""
    product = Product.objects.select_for_update().select_related("app__publisher").get(pk=product.pk)
    message = message.strip()
    if not product.waiting:
        raise ShopError("This one does not wait any more: its merchant took it back, or it is decided.")
    if version != product.version:
        raise ShopError("The merchant changed it since you opened this page. Look at it again.")
    if action not in (RELEASE, ASK):
        raise ShopError("Release it, or ask for a change.")
    if action == ASK and not message:
        raise ShopError("Say what to change: the merchant reads it.")
    app = product.app
    if action == RELEASE:
        if not app.publisher.approved:
            raise ShopError("The merchant is not in good standing.")
        if problems := problems_of(product):
            raise ShopError("It lacks " + ", ".join(problems) + " by now: ask for a change.")
    product.submitted_at, product.review_message = None, message if action == ASK else ""
    product.reviewed_by = actor if getattr(actor, "pk", None) else None
    if action == RELEASE:
        product.confirmed_at = timezone.now()
    product.save(update_fields=["submitted_at", "review_message", "reviewed_by", "confirmed_at"])
    audit(actor, f"product.{action}", "app", app.app_id, shop=product.shop, message=message)
    page = f"{settings.BASE_URL}/console/products/{app.app_id}/"
    if action == RELEASE:
        _go_live(product, actor)
        subject, text = f"{app.name} is released", f"{app.name} is in the {product.shop_name.lower()} now."
    else:
        subject, text = f"{app.name} needs a change", f"{app.name} is not in the {product.shop_name.lower()} yet. Change it and send it again:"
    transaction.on_commit(lambda: notify(app.publisher, subject, "\n\n".join(filter(None, (text, message, page)))))
    return product


def _go_live(product: Product, actor) -> None:
    now = timezone.now()
    product.published_at, product.submitted_at = now, None
    product.save(update_fields=["published_at", "submitted_at"])
    app = product.app
    app.first_published = app.first_published or now
    app.last_published = now
    app.save(update_fields=["first_published", "last_published"])
    audit(actor, "product.publish", "app", app.app_id, shop=product.shop)


def unpublish(product: Product, actor) -> None:
    """Out of the shop, or back from the operator's list."""
    product.published_at = product.submitted_at = None
    product.save(update_fields=["published_at", "submitted_at"])
    audit(actor, "product.unpublish", "app", product.app.app_id, shop=product.shop)


def record_view(product: Product) -> None:
    Product.objects.filter(pk=product.pk).update(views=F("views") + 1)
