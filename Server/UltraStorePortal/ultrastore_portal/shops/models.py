"""What a shop needs beyond an app: the product's facts, its pictures and
tracks, the reviews from paid orders, the basket and the checkout of
several sellers at once, the delivery of goods, and a trade offer's quote
requests. The listing itself (name, texts, price, publisher, visibility,
featured, suspended) is the App row the Product belongs to."""

from __future__ import annotations

import hashlib
import json
import secrets
from decimal import Decimal
from urllib.parse import urlsplit

from django.conf import settings
from django.core.validators import MaxValueValidator, MinValueValidator
from django.db import models
from django.db.models.signals import post_delete
from django.dispatch import receiver
from django.urls import reverse
from django.utils import timezone

from ..billing.models import Order
from ..store import pictures
from ..store.models import App, Publisher
from . import constants


def product_path(product: "Product", file_name: str) -> str:
    return f"products/{product.app.app_id}/{secrets.token_hex(4)}-{file_name.rsplit('/', 1)[-1][-80:]}"


def picture_path(image: "ProductImage", file_name: str) -> str:
    return f"products/{image.product.app.app_id}/pic-{secrets.token_hex(4)}.{file_name.rsplit('.', 1)[-1].lower()}"


def track_path(track: "Track", file_name: str) -> str:
    return f"products/{track.product.app.app_id}/track-{secrets.token_hex(4)}-{file_name.rsplit('/', 1)[-1][-80:]}"


def duration_label(seconds: int) -> str:
    if not seconds:
        return ""
    hours, rest = divmod(int(seconds), 3600)
    minutes, secs = divmod(rest, 60)
    return f"{hours}:{minutes:02d}:{secs:02d}" if hours else f"{minutes}:{secs:02d}"


class ProductQuerySet(models.QuerySet):
    def live(self):
        """What the shops show: a published product of an approved publisher
        that is not suspended, listed."""
        return self.filter(published_at__isnull=False, app__suspended=False, app__visibility="listed",
                           app__publisher__state=Publisher.APPROVED).select_related("app__publisher")

    def in_shop(self, shop: str):
        return self.live().filter(shop=shop)


class Product(models.Model):
    """A product's facts. Which of them apply follows from the kind."""

    app = models.OneToOneField(App, on_delete=models.CASCADE, related_name="product")
    shop = models.CharField(max_length=8, choices=constants.SHOPS, db_index=True)
    genre = models.CharField(max_length=32, blank=True, db_index=True, help_text="The department, category, topic or genre.")
    creator = models.CharField(max_length=120, blank=True, help_text="The brand, manufacturer, channel, artist or author.")
    regular_price = models.DecimalField(max_digits=9, decimal_places=2, null=True, blank=True, validators=[MinValueValidator(0)],
                                        help_text="The price before a deal; shown struck through while the deal lasts.")
    deal_until = models.DateField(null=True, blank=True)
    published_at = models.DateTimeField(null=True, blank=True, db_index=True)
    # The operator's look before it is in the shop the first time (services.publish).
    submitted_at = models.DateTimeField(null=True, blank=True, db_index=True, editable=False, help_text="Sent to the operator and not decided yet.")
    confirmed_at = models.DateTimeField(null=True, blank=True, editable=False, help_text="Released once: from then on its merchant publishes it and takes it down alone.")
    review_message = models.TextField(blank=True, editable=False, help_text="What the operator asked to change.")
    reviewed_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+", editable=False)
    # Goods (the marketplace).
    stock = models.PositiveIntegerField(default=0, help_text="How many are left; 0 is sold out.")
    condition = models.CharField(max_length=16, choices=constants.CONDITIONS, default="new")
    delivery_days = models.PositiveSmallIntegerField(default=3, help_text="Working days to the door.")
    delivery_price = models.DecimalField(max_digits=7, decimal_places=2, default=0, validators=[MinValueValidator(0)])
    free_delivery_from = models.DecimalField(max_digits=9, decimal_places=2, null=True, blank=True, validators=[MinValueValidator(0)],
                                             help_text="Delivery is free from this order value with you.")
    returns_days = models.PositiveSmallIntegerField(default=constants.RETURN_DAYS_DEFAULT, help_text="Days after delivery a buyer may send it back.")
    sku = models.CharField("SKU", max_length=40, blank=True)
    # A trade offer (B2B).
    unit = models.CharField(max_length=8, choices=constants.UNITS, default="piece")
    min_order = models.PositiveIntegerField("minimum order", default=1)
    lead_time_days = models.PositiveSmallIntegerField(default=14)
    price_tiers = models.CharField(max_length=200, blank=True,
                                   help_text="The unit price from a quantity, separated by commas: 100:9.50, 1000:8.20. Below the first quantity the list price applies.")
    samples = models.BooleanField(default=False, help_text="A sample can be ordered first.")
    origin_country = models.CharField(max_length=2, blank=True, help_text="Where it is made: DE, CN ...")
    # Media (a video, an album or a podcast, an e-book or an audiobook).
    file = models.FileField(upload_to=product_path, blank=True, help_text="What the buyer gets: the e-book, the audiobook, the video.")
    sample = models.FileField(upload_to=product_path, blank=True, help_text="A sample everyone may read, hear or watch.")
    duration_seconds = models.PositiveIntegerField(default=0)
    pages = models.PositiveIntegerField(default=0)
    isbn = models.CharField("ISBN", max_length=20, blank=True)
    language = models.CharField(max_length=8, blank=True)
    narrator = models.CharField(max_length=120, blank=True)
    series = models.CharField(max_length=120, blank=True)
    series_part = models.PositiveSmallIntegerField(default=0)
    companion = models.ForeignKey("self", null=True, blank=True, on_delete=models.SET_NULL, related_name="companions",
                                  help_text="The other edition of the same title: the audiobook of an e-book, the e-book of an audiobook.")
    licence = models.CharField(max_length=16, choices=constants.LICENCES, blank=True, default="")
    chapters = models.TextField(blank=True, max_length=4000, help_text="One a line: the time and the title - 00:00 Intro, 03:20 The first move.")
    explicit = models.BooleanField(default=False)
    # Counted.
    views = models.PositiveBigIntegerField(default=0, editable=False, help_text="Plays, views or reads of the sample.")
    sold = models.PositiveBigIntegerField(default=0, editable=False)
    rating_avg = models.DecimalField(max_digits=2, decimal_places=1, default=0, editable=False)
    rating_count = models.PositiveIntegerField(default=0, editable=False)
    created = models.DateTimeField(auto_now_add=True)
    updated = models.DateTimeField(auto_now=True)

    objects = ProductQuerySet.as_manager()

    class Meta:
        ordering = ["-published_at", "-created"]

    def __str__(self) -> str:
        return f"{self.app.name} ({self.kind})"

    @property
    def kind(self) -> str:
        return self.app.kind

    @property
    def kind_name(self) -> str:
        return constants.KIND_NAMES.get(self.kind, self.kind)

    @property
    def shop_name(self) -> str:
        return constants.SHOP_NAMES.get(self.shop, self.shop)

    @property
    def genre_name(self) -> str:
        return constants.GENRE_NAMES.get(self.shop, {}).get(self.genre, "")

    @property
    def live(self) -> bool:
        return self.published_at is not None and not self.app.suspended and self.app.publisher.approved

    @property
    def waiting(self) -> bool:
        """Sent to the operator, who has not decided yet."""
        return self.submitted_at is not None

    @property
    def version(self) -> str:
        """Names what the operator is looking at: a decision on a product
        its merchant changed since is refused."""
        app = self.app
        seen = [app.name, app.summary, app.description, app.tags, app.price_label, app.icon.name, self.genre, self.creator, self.file.name, self.sample.name,
                self.chapters, [image.image.name for image in self.images.all()], [[track.title, track.file.name] for track in self.tracks.all()]]
        return hashlib.sha256(json.dumps([str(part) for part in seen]).encode()).hexdigest()[:16]

    @property
    def is_media(self) -> bool:
        return self.kind in constants.MEDIA_KINDS

    @property
    def has_tracks(self) -> bool:
        return self.kind in constants.TRACK_KINDS

    @property
    def is_deal(self) -> bool:
        return bool(self.regular_price and self.app.price and self.regular_price > self.app.price
                    and (self.deal_until is None or self.deal_until >= timezone.localdate()))

    @property
    def deal_percent(self) -> int:
        if not self.is_deal:
            return 0
        return int(round(100 - float(self.app.price) * 100 / float(self.regular_price)))

    @property
    def in_stock(self) -> bool:
        return self.kind != "goods" or self.stock > 0

    @property
    def low_stock(self) -> bool:
        return self.kind == "goods" and 0 < self.stock <= constants.LOW_STOCK

    @property
    def delivery_label(self) -> str:
        if self.kind != "goods":
            return ""
        price = "free delivery" if not self.delivery_price else f"delivery {self.delivery_price:.2f} {self.app.currency}"
        if self.delivery_price and self.free_delivery_from is not None:
            price += f", free from {self.free_delivery_from:.2f}"
        return f"{price}, {self.delivery_days} working day{'s' if self.delivery_days != 1 else ''}"

    @property
    def condition_name(self) -> str:
        return constants.CONDITION_NAMES.get(self.condition, "")

    @property
    def unit_name(self) -> str:
        return constants.UNIT_NAMES.get(self.unit, self.unit)

    @property
    def licence_name(self) -> str:
        return constants.LICENCE_NAMES.get(self.licence, "")

    @property
    def duration_label(self) -> str:
        return duration_label(self.duration_seconds)

    @property
    def is_short(self) -> bool:
        return self.kind == "video" and 0 < self.duration_seconds <= constants.SHORT_SECONDS

    @property
    def tiers(self) -> list[tuple[int, Decimal]]:
        """The quantity tiers of a trade offer, lowest quantity first."""
        out: list[tuple[int, Decimal]] = []
        for part in self.price_tiers.split(","):
            if ":" not in part:
                continue
            quantity, price = part.split(":", 1)
            try:
                out.append((int(quantity.strip()), Decimal(price.strip()).quantize(Decimal("0.01"))))
            except (ValueError, ArithmeticError):
                continue
        return sorted(out)

    def price_for(self, quantity: int) -> Decimal | None:
        """The unit price at a quantity: the list price, or a tier's."""
        price = self.app.price
        for at, unit_price in self.tiers:
            if quantity >= at:
                price = unit_price
        return price

    @property
    def chapter_list(self) -> list[tuple[str, str]]:
        out = []
        for line in self.chapters.splitlines():
            line = line.strip()
            if not line:
                continue
            time, _, title = line.partition(" ")
            out.append((time, title.strip() or time))
        return out

    @property
    def stars(self) -> list[bool]:
        return [i < round(float(self.rating_avg)) for i in range(5)]

    def get_absolute_url(self) -> str:
        return reverse("shops:product", args=[self.shop, self.app.app_id])

    def rating_rows(self) -> list[dict]:
        """The distribution of the ratings, five stars first."""
        counts = {row["rating"]: row["n"] for row in self.reviews.values("rating").annotate(n=models.Count("id"))}
        total = sum(counts.values()) or 1
        return [{"stars": s, "count": counts.get(s, 0), "percent": round(counts.get(s, 0) * 100 / total)} for s in (5, 4, 3, 2, 1)]

    def recount(self) -> None:
        agg = self.reviews.aggregate(n=models.Count("id"), avg=models.Avg("rating"))
        self.rating_count = agg["n"] or 0
        self.rating_avg = Decimal(str(round(agg["avg"] or 0, 1)))
        self.save(update_fields=["rating_count", "rating_avg"])


class ProductImage(models.Model):
    product = models.ForeignKey(Product, on_delete=models.CASCADE, related_name="images")
    image = models.ImageField(upload_to=picture_path)
    variants = models.JSONField(default=dict, blank=True, editable=False)   # store/pictures.py
    position = models.PositiveIntegerField(default=0)
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["position", "id"]

    def save(self, *args, **kwargs) -> None:
        super().save(*args, **kwargs)
        pictures.prepare(self, "image", "variants", pictures.PICTURE)

    @property
    def picture(self) -> pictures.Picture:
        return pictures.Picture(self.image, self.variants)


@receiver(post_delete, sender=ProductImage)
def picture_files_removed(sender, instance: ProductImage, **kwargs) -> None:
    """A product's picture removed takes its file and its variants along."""
    pictures.remove_files(instance.variants)
    if instance.image:
        instance.image.delete(save=False)


class Track(models.Model):
    """A track of an album, an episode of a podcast."""

    product = models.ForeignKey(Product, on_delete=models.CASCADE, related_name="tracks")
    position = models.PositiveIntegerField(default=1)
    title = models.CharField(max_length=160)
    duration_seconds = models.PositiveIntegerField(default=0)
    file = models.FileField(upload_to=track_path, blank=True)
    explicit = models.BooleanField(default=False)
    plays = models.PositiveBigIntegerField(default=0, editable=False)
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["position", "id"]

    def __str__(self) -> str:
        return f"{self.position}. {self.title}"

    @property
    def duration_label(self) -> str:
        return duration_label(self.duration_seconds)


class Review(models.Model):
    """A buyer's review, one per paid order: the stars come from delivered
    orders and nowhere else."""

    product = models.ForeignKey(Product, on_delete=models.CASCADE, related_name="reviews")
    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="review")
    rating = models.PositiveSmallIntegerField(validators=[MinValueValidator(1), MaxValueValidator(5)])
    title = models.CharField(max_length=120, blank=True)
    text = models.TextField(max_length=4000, blank=True)
    name = models.CharField(max_length=60, blank=True, help_text="How the reviewer signs; empty: the first part of the email.")
    finished = models.BooleanField(default=False, help_text="Read, listened or watched to the end.")
    reply = models.TextField(max_length=2000, blank=True)
    replied_at = models.DateTimeField(null=True, blank=True)
    created = models.DateTimeField(auto_now_add=True, db_index=True)

    class Meta:
        ordering = ["-created"]

    @property
    def signed(self) -> str:
        if self.name:
            return self.name
        email = self.order.payer_email or ""
        return email.split("@", 1)[0] or "A buyer"

    @property
    def stars(self) -> list[bool]:
        return [i < self.rating for i in range(5)]


class Basket(models.Model):
    """What a visitor is about to buy; the key is kept in their session."""

    key = models.CharField(max_length=40, unique=True, editable=False)
    user = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="baskets")
    created = models.DateTimeField(auto_now_add=True)
    updated = models.DateTimeField(auto_now=True)

    def save(self, *args, **kwargs):
        if not self.key:
            self.key = secrets.token_urlsafe(24)
        super().save(*args, **kwargs)

    def active_lines(self):
        return [line for line in self.lines.select_related("product__app__publisher") if not line.saved]

    def saved_lines(self):
        return [line for line in self.lines.select_related("product__app__publisher") if line.saved]

    @property
    def count(self) -> int:
        return sum(line.quantity for line in self.lines.all() if not line.saved)

    def groups(self) -> list[dict]:
        """The lines by seller, each with its goods total and its delivery."""
        by_seller: dict[int, dict] = {}
        for line in self.active_lines():
            seller = line.product.app.publisher
            group = by_seller.setdefault(seller.pk, {"seller": seller, "lines": [], "goods": Decimal("0"), "delivery": Decimal("0"),
                                                     "currency": line.product.app.currency, "free_from": None})
            group["lines"].append(line)
            group["goods"] += line.total
        for group in by_seller.values():
            group["delivery"] = delivery_for(group["lines"], group["goods"])
            thresholds = [l.product.free_delivery_from for l in group["lines"] if l.product.kind == "goods" and l.product.free_delivery_from is not None]
            group["free_from"] = min(thresholds) if thresholds else None
            group["missing"] = (group["free_from"] - group["goods"]) if group["free_from"] is not None and group["goods"] < group["free_from"] else None
            group["total"] = group["goods"] + group["delivery"]
        return list(by_seller.values())

    def total(self) -> Decimal:
        return sum((g["total"] for g in self.groups()), Decimal("0"))


def delivery_for(lines, goods_total: Decimal) -> Decimal:
    """One seller's delivery charge for these lines: the dearest line's
    delivery price, waived from the lowest free-delivery threshold."""
    goods = [l for l in lines if l.product.kind == "goods"]
    if not goods:
        return Decimal("0")
    thresholds = [l.product.free_delivery_from for l in goods if l.product.free_delivery_from is not None]
    if thresholds and goods_total >= min(thresholds):
        return Decimal("0")
    return max(l.product.delivery_price for l in goods)


class BasketLine(models.Model):
    basket = models.ForeignKey(Basket, on_delete=models.CASCADE, related_name="lines")
    product = models.ForeignKey(Product, on_delete=models.CASCADE, related_name="+")
    quantity = models.PositiveIntegerField(default=1)
    saved = models.BooleanField(default=False)
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["created"]
        constraints = [models.UniqueConstraint(fields=["basket", "product"], name="shops_one_line_per_product")]

    @property
    def unit_price(self) -> Decimal:
        return self.product.price_for(self.quantity) or Decimal("0")

    @property
    def total(self) -> Decimal:
        return self.unit_price * self.quantity


def _checkout_id() -> str:
    return "C" + secrets.token_hex(8).upper()


def _checkout_secret() -> str:
    return secrets.token_urlsafe(32)


class Checkout(models.Model):
    """One payment for a basket: an order per line, the sellers each with
    their own, the provider's transaction this one. The address is the
    delivery address of its goods."""

    public_id = models.CharField(max_length=32, unique=True, default=_checkout_id, editable=False)
    secret = models.CharField(max_length=64, default=_checkout_secret, editable=False)
    total = models.DecimalField(max_digits=10, decimal_places=2)
    currency = models.CharField(max_length=3)
    payer_email = models.EmailField()
    country = models.CharField(max_length=2, blank=True)
    name = models.CharField(max_length=120, blank=True)
    street = models.CharField(max_length=200, blank=True)
    postcode = models.CharField(max_length=20, blank=True)
    city = models.CharField(max_length=120, blank=True)
    buyer = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="checkouts")
    created = models.DateTimeField(auto_now_add=True, db_index=True)

    class Meta:
        ordering = ["-created"]

    @property
    def paid(self) -> bool:
        orders = list(self.orders.all())
        return bool(orders) and all(o.paid_at for o in orders)

    @property
    def address(self) -> str:
        return ", ".join(part for part in (self.name, self.street, f"{self.postcode} {self.city}".strip(), self.country) if part)

    @property
    def needs_address(self) -> bool:
        return any(o.app.kind == "goods" for o in self.orders.select_related("app"))


class Delivery(models.Model):
    """Where goods go and how far they got."""

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="delivery")
    name = models.CharField(max_length=120)
    street = models.CharField(max_length=200)
    postcode = models.CharField(max_length=20)
    city = models.CharField(max_length=120)
    country = models.CharField(max_length=2)
    state = models.CharField(max_length=12, choices=constants.DELIVERY_STATES, default="preparing", db_index=True)
    carrier = models.CharField(max_length=60, blank=True)
    tracking = models.CharField(max_length=80, blank=True)
    tracking_url = models.URLField(max_length=500, blank=True)   # the carrier's page of this parcel, checked by progress.tracking_link
    shipped_at = models.DateTimeField(null=True, blank=True)
    delivered_at = models.DateTimeField(null=True, blank=True)
    return_requested_at = models.DateTimeField(null=True, blank=True)
    return_reason = models.CharField(max_length=300, blank=True)
    returned_at = models.DateTimeField(null=True, blank=True)
    # What the buyer was told (progress.py): when something last happened,
    # and up to when their app has shown it.
    news_at = models.DateTimeField(null=True, blank=True, editable=False)
    seen_at = models.DateTimeField(null=True, blank=True, editable=False)
    reminded_at = models.DateTimeField(null=True, blank=True, editable=False)   # when the seller last was, to send it (selling.py)

    @property
    def address(self) -> str:
        """Empty for goods that were bought without the basket, which asks for it."""
        return ", ".join(part for part in (self.name, self.street, f"{self.postcode} {self.city}".strip(), self.country) if part)

    @property
    def tracking_host(self) -> str:
        """Where the tracking link leads, for whoever is about to follow it."""
        return (urlsplit(self.tracking_url).hostname or "").removeprefix("www.")

    @property
    def cancelled(self) -> bool:
        """The money went back before the parcel was sent."""
        return self.state == "preparing" and self.order.revoked

    @property
    def has_news(self) -> bool:
        return self.news_at is not None and (self.seen_at is None or self.news_at > self.seen_at)

    @property
    def may_return(self) -> bool:
        if self.state != "delivered" or self.return_requested_at or not self.delivered_at:
            return False
        days = self.order.app.product.returns_days
        return timezone.now() <= self.delivered_at + timezone.timedelta(days=days)


class QuoteRequest(models.Model):
    """A buyer asks a trade offer's supplier for a price at a quantity."""

    product = models.ForeignKey(Product, on_delete=models.CASCADE, related_name="quotes")
    name = models.CharField(max_length=120)
    company = models.CharField(max_length=160, blank=True)
    email = models.EmailField()
    quantity = models.PositiveIntegerField()
    message = models.TextField(max_length=2000, blank=True)
    answer = models.TextField(max_length=4000, blank=True)
    answered_at = models.DateTimeField(null=True, blank=True)
    created = models.DateTimeField(auto_now_add=True, db_index=True)

    class Meta:
        ordering = ["-created"]
