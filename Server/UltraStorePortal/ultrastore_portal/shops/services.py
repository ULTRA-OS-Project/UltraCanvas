"""What the shops do: the basket in the session, the checkout of several
sellers in one payment, what follows a paid order (stock, counts, the
delivery), reviews and quote requests, publishing a product.

Version: 0.25.0 - a parcel is sent and delivered once; an affiliate's
                  commission is told of both (_moved), and the buyer
                  (progress.py), with the seller's tracking link; every
                  order of goods has a delivery to mark
"""

from __future__ import annotations

from decimal import Decimal

from django.db import transaction
from django.db.models import F
from django.utils import timezone

from ..billing import services as billing
from ..billing.models import Order
from ..store.services import audit
from . import constants, progress
from .models import Basket, BasketLine, Checkout, Delivery, Product, QuoteRequest, Review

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
    of goods from the checkout's address."""
    product = Product.objects.select_for_update().get(app=order.app)
    product.sold += order.quantity
    if product.kind == "goods":
        product.stock = max(0, product.stock - order.quantity)
        checkout = order.checkout
        if not hasattr(order, "delivery"):   # bought outside the basket, nobody was asked for an address: the parcel is marked all the same
            to = {name: getattr(checkout, name) for name in ("name", "street", "postcode", "city", "country")} if checkout is not None else {}
            Delivery.objects.create(order=order, **to)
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


def publish(product: Product, actor) -> list[str]:
    problems = problems_of(product)
    if problems:
        return problems
    now = timezone.now()
    product.published_at = now
    product.save(update_fields=["published_at"])
    app = product.app
    app.first_published = app.first_published or now
    app.last_published = now
    app.save(update_fields=["first_published", "last_published"])
    audit(actor, "product.publish", "app", app.app_id, shop=product.shop)
    return []


def unpublish(product: Product, actor) -> None:
    product.published_at = None
    product.save(update_fields=["published_at"])
    audit(actor, "product.unpublish", "app", product.app.app_id, shop=product.shop)


def record_view(product: Product) -> None:
    Product.objects.filter(pk=product.pk).update(views=F("views") + 1)
