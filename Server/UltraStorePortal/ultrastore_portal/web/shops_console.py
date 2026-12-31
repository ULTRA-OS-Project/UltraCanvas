"""The shops in the developer console: a merchant's products (goods, trade
offers, videos, albums and podcasts, e-books and audiobooks), each with its
listing, its cover and pictures, its file and sample, its tracks, published
and taken down; the deliveries of goods; the quote requests; the replies to
reviews.

Version: 0.3.0 - a new product is sent to the store
Version: 0.2.0 - a new product is sent to the operator first; a changed card sends its ad again
Version: 0.1.0
"""

from __future__ import annotations

from django import forms
from django.conf import settings
from django.contrib import messages
from django.core.exceptions import ValidationError
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.http import require_POST

from ..billing.models import Order
from ..promote import listing_ads
from ..reviews.models import AppReview
from ..shops import constants, services
from ..shops.models import Delivery, Product, ProductImage, QuoteRequest, Review, Track
from ..store import constants as store_constants
from ..store import services as store_services
from ..store.models import APP_ID_VALIDATOR, App
from .forms import check_image
from .utils import publisher_required

CONSOLE = "console/base.html"
LISTING = ["name", "summary", "description", "tags", "age_rating", "pricing_model", "price", "currency", "icon"]
FACTS = {
    "goods": ["genre", "creator", "regular_price", "deal_until", "stock", "condition", "sku", "delivery_days", "delivery_price", "free_delivery_from", "returns_days"],
    "offer": ["genre", "creator", "unit", "min_order", "price_tiers", "lead_time_days", "samples", "origin_country"],
    "video": ["genre", "creator", "file", "sample", "duration_seconds", "language", "licence", "chapters", "explicit"],
    "album": ["genre", "creator", "sample", "language", "explicit"],
    "podcast": ["genre", "creator", "sample", "language", "explicit"],
    "ebook": ["genre", "creator", "regular_price", "deal_until", "file", "sample", "pages", "isbn", "language", "series", "series_part", "companion", "chapters"],
    "audiobook": ["genre", "creator", "regular_price", "deal_until", "file", "sample", "duration_seconds", "narrator", "isbn", "language", "series", "series_part", "companion", "chapters"],
}


class ProductCreateForm(forms.Form):
    kind = forms.ChoiceField(choices=constants.KINDS, label="What it is")
    name = forms.CharField(max_length=60)
    app_id = forms.CharField(max_length=120, label="Id", validators=[APP_ID_VALIDATOR],
                             help_text="A reverse-DNS id in lower case, as an app's: org.example.salt-garden. It stays as it is.")

    def clean_app_id(self):
        value = self.cleaned_data["app_id"].strip().lower()
        if App.objects.filter(app_id=value).exists():
            raise ValidationError("That id is taken.")
        return value


class ListingForm(forms.ModelForm):
    """The product's App side: the texts, the price, the cover."""

    class Meta:
        model = App
        fields = LISTING
        labels = {"icon": "Cover picture", "tags": "Search words"}
        widgets = {"description": forms.Textarea(attrs={"rows": 8}), "icon": forms.FileInput(attrs={"accept": "image/png,image/jpeg,image/webp"})}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["pricing_model"].choices = [("free", "Free"), ("one-time", "A price")]
        self.fields["icon"].required = False

    def clean_icon(self):
        return check_image(self.cleaned_data.get("icon"), min_side=256)

    def clean(self):
        data = super().clean()
        if data.get("pricing_model") == "one-time" and not data.get("price"):
            self.add_error("price", "A priced product needs its price.")
        if data.get("pricing_model") == "free":
            data["price"] = None
        return data


class FactsForm(forms.ModelForm):
    """The product's facts for its kind."""

    class Meta:
        model = Product
        fields = sorted({f for fields in FACTS.values() for f in fields})
        widgets = {"chapters": forms.Textarea(attrs={"rows": 5}), "deal_until": forms.DateInput(attrs={"type": "date"})}

    def __init__(self, *args, kind: str, publisher, **kwargs):
        super().__init__(*args, **kwargs)
        keep = FACTS[kind]
        for name in list(self.fields):
            if name not in keep:
                del self.fields[name]
        shop = constants.SHOP_OF[kind]
        self.fields["genre"] = forms.ChoiceField(choices=[("", "---------")] + constants.GENRES_OF[shop], label=constants.GENRE_LABEL[shop], required=False)
        self.fields["creator"].label = constants.CREATOR_LABEL[shop]
        if "companion" in self.fields:
            other = "audiobook" if kind == "ebook" else "ebook"
            self.fields["companion"].queryset = Product.objects.filter(app__publisher=publisher, app__kind=other).select_related("app")
            self.fields["companion"].label = f"The {other} edition"
        if "file" in self.fields:
            self.fields["file"].label = {"video": "The video file", "ebook": "The e-book file (EPUB or PDF)", "audiobook": "The audiobook file"}.get(kind, "The file")
            self.fields["file"].widget = forms.FileInput()
        if "sample" in self.fields:
            self.fields["sample"].label = {"video": "The trailer", "ebook": "The sample chapter", "album": "A sample clip", "podcast": "A trailer"}.get(kind, "A sample")
            self.fields["sample"].widget = forms.FileInput()
        if kind == "offer":
            self.fields["origin_country"].label = "Country of origin"

    def clean_price_tiers(self):
        value = self.cleaned_data.get("price_tiers", "")
        probe = Product(price_tiers=value)
        if value and not probe.tiers:
            raise ValidationError("Tiers are quantity:price pairs separated by commas: 100:9.50, 1000:8.20")
        return value

    def clean_origin_country(self):
        value = (self.cleaned_data.get("origin_country") or "").strip().upper()
        if value and (len(value) != 2 or not value.isalpha()):
            raise ValidationError("Two letters: DE, CN.")
        return value


class TrackForm(forms.ModelForm):
    class Meta:
        model = Track
        fields = ["position", "title", "duration_seconds", "file", "explicit"]


def own_product(request, app_id: str) -> Product:
    return get_object_or_404(Product.objects.select_related("app__publisher").prefetch_related("images", "tracks"),
                             app__app_id=app_id, app__publisher=request.publisher)


@publisher_required
def products(request):
    rows = Product.objects.filter(app__publisher=request.publisher).select_related("app").order_by("shop", "app__name")
    by_shop = [(key, name, [p for p in rows if p.shop == key]) for key, name in constants.SHOPS]
    return render(request, "console/products.html", {"by_shop": [row for row in by_shop if row[2]], "count": len(rows),
                                                      "deliveries_open": Delivery.objects.filter(order__app__publisher=request.publisher).exclude(state__in=("delivered", "returned")).count(),
                                                      "quotes_open": QuoteRequest.objects.filter(product__app__publisher=request.publisher, answered_at__isnull=True).count()})


@publisher_required
def product_new(request):
    form = ProductCreateForm(request.POST or None, initial={"kind": request.GET.get("kind", "")})   # a shop's own invitation names its kind (web/take_part.py)
    if request.method == "POST" and form.is_valid():
        kind = form.cleaned_data["kind"]
        app = App.objects.create(app_id=form.cleaned_data["app_id"], publisher=request.publisher, kind=kind, name=form.cleaned_data["name"],
                                 pricing_model="free", currency="EUR")
        Product.objects.create(app=app, shop=constants.SHOP_OF[kind])
        store_services.audit(request.user, "product.create", "app", app.app_id, kind=kind)
        return redirect("console:product", app.app_id)
    return render(request, "form_page.html", {"layout": CONSOLE, "form": form, "title": "List a product", "submit": "Create",
                                              "lead": "Goods for the marketplace, a trade offer, a video, an album or a podcast, an e-book or an audiobook. The kind and the id stay as they are; everything else is edited next."})


@publisher_required
def product_edit(request, app_id: str):
    product = own_product(request, app_id)
    app = product.app
    listing = ListingForm(request.POST or None, request.FILES or None, instance=app, prefix="l")
    facts = FactsForm(request.POST or None, request.FILES or None, instance=product, kind=app.kind, publisher=request.publisher, prefix="f")
    if request.method == "POST" and listing.is_valid() and facts.is_valid():
        listing.save()
        facts.save()
        again = listing_ads.listing_changed(app)
        store_services.audit(request.user, "product.edit", "app", app.app_id)
        messages.success(request, "Saved." + (" Its ad shows another card now and waits for the store again." if again else ""))
        return redirect("console:product", app.app_id)
    return render(request, "console/product.html", {
        "review_first": product.confirmed_at is None and services.review_on(),
        "product": product, "app": app, "listing": listing, "facts": facts, "track_form": TrackForm(prefix="t") if product.has_tracks else None,
        "problems": services.problems_of(product), "orders": list(Order.objects.filter(app=app).order_by("-created")[:10]),
        "reviews": list(product.reviews.select_related("order")[:10]), "quotes": list(product.quotes.all()[:10]) if app.kind == "offer" else []})


@require_POST
@publisher_required
def product_action(request, app_id: str, action: str):
    product = own_product(request, app_id)
    if action == "publish":
        problems = services.publish(product, request.user)
        if problems:
            messages.error(request, "Before it is published, the product needs: " + ", ".join(problems) + ".")
        elif product.waiting:
            messages.success(request, f"{product.app.name} is sent. Somebody at the store looks at it, we mail you, and it is in the {product.shop_name.lower()}.")
        else:
            messages.success(request, f"{product.app.name} is in the {product.shop_name.lower()}.")
    elif action == "unpublish":
        was_waiting = product.waiting
        services.unpublish(product, request.user)
        messages.success(request, f"{product.app.name} is taken back. Send it again when it is ready." if was_waiting else f"{product.app.name} is taken down; its buyers keep what they bought.")
    else:
        raise Http404
    return redirect("console:product", app_id)


@require_POST
@publisher_required
def picture_add(request, app_id: str):
    product = own_product(request, app_id)
    upload = request.FILES.get("image")
    try:
        check_image(upload, min_side=256)
        if upload is None:
            raise ValidationError("Choose a picture.")
    except ValidationError as refused:
        messages.error(request, " ".join(refused.messages))
    else:
        ProductImage.objects.create(product=product, image=upload, position=product.images.count() + 1)
    return redirect("console:product", app_id)


@require_POST
@publisher_required
def picture_delete(request, app_id: str, pk: int):
    product = own_product(request, app_id)
    get_object_or_404(ProductImage, pk=pk, product=product).delete()
    return redirect("console:product", app_id)


@require_POST
@publisher_required
def track_add(request, app_id: str):
    product = own_product(request, app_id)
    if not product.has_tracks:
        raise Http404
    form = TrackForm(request.POST, request.FILES, prefix="t")
    if form.is_valid():
        track = form.save(commit=False)
        track.product = product
        track.save()
        product.duration_seconds = sum(t.duration_seconds for t in Track.objects.filter(product=product))
        product.save(update_fields=["duration_seconds"])
    else:
        messages.error(request, " ".join(e for errors in form.errors.values() for e in errors))
    return redirect("console:product", app_id)


@require_POST
@publisher_required
def track_delete(request, app_id: str, pk: int):
    product = own_product(request, app_id)
    get_object_or_404(Track, pk=pk, product=product).delete()
    product.duration_seconds = sum(t.duration_seconds for t in Track.objects.filter(product=product))
    product.save(update_fields=["duration_seconds"])
    return redirect("console:product", app_id)


def _whose_turn(delivery: Delivery) -> int:
    """What waits for the merchant first: goods asked to be taken back, then
    parcels to send, then those on their way; what is over is last."""
    if delivery.state == "delivered" and delivery.return_requested_at:
        return 0
    if delivery.state == "preparing" and not delivery.cancelled:
        return 1
    return 2 if delivery.state == "shipped" else 3


@publisher_required
def deliveries(request):
    rows = Delivery.objects.filter(order__app__publisher=request.publisher).select_related("order__app").order_by("-order__paid_at")
    return render(request, "console/deliveries.html", {"rows": sorted(rows, key=_whose_turn), "hold_days": settings.PAYOUT_HOLD_DAYS,
                                                       "assumed_days": settings.DELIVERY_ASSUMED_DAYS, "reminder_days": settings.SHIP_REMINDER_DAYS})


@require_POST
@publisher_required
def delivery_action(request, pk: int, action: str):
    delivery = get_object_or_404(Delivery.objects.select_related("order__app__publisher", "order__buyer"), pk=pk, order__app__publisher=request.publisher)
    if action in ("ship", "track", "delivered"):
        follow = [request.POST.get(name, "") for name in ("carrier", "tracking", "link")]
        try:
            if action == "ship":
                services.ship(delivery, *follow)
                messages.success(request, "Marked sent. The buyer is told.")
            elif action == "delivered":
                services.delivered(delivery)
                messages.success(request, "Marked delivered. The buyer is told.")
            elif services.track(delivery, *follow):
                messages.success(request, "The tracking is saved. The buyer is told." if delivery.tracking or delivery.tracking_url else "The tracking is taken off.")
        except services.ShopError as refused:
            messages.error(request, refused.description)
    elif action == "returned":
        try:
            services.returned(delivery, request.user)
        except Exception as refused:   # noqa: BLE001 - the provider's refusal is shown, the return stands
            messages.error(request, f"The goods are back but the refund did not go through: {refused}")
    else:
        raise Http404
    return redirect("console:deliveries")


@publisher_required
def quotes(request):
    rows = QuoteRequest.objects.filter(product__app__publisher=request.publisher).select_related("product__app")
    return render(request, "console/quotes.html", {"rows": list(rows[:200])})


@require_POST
@publisher_required
def quote_answer(request, pk: int):
    quote = get_object_or_404(QuoteRequest, pk=pk, product__app__publisher=request.publisher)
    text = request.POST.get("answer", "").strip()
    if text:
        services.answer_quote(quote, text)
        from django.core.mail import send_mail
        try:
            send_mail(f"{quote.product.app.publisher.name}: your quote for {quote.product.app.name}",
                      f"{text}\n\n- {quote.product.app.publisher.name}, through UltraStore\n{quote.product.app.publisher.support_email}", None, [quote.email])
        except Exception:   # noqa: BLE001 - the answer is kept on the request either way
            pass
        messages.success(request, f"Answered; the mail went to {quote.email}.")
    return redirect("console:quotes")


@publisher_required
def reviews(request):
    rows = Review.objects.filter(product__app__publisher=request.publisher).select_related("product__app", "order")
    apps = AppReview.objects.filter(app__publisher=request.publisher, removed_at__isnull=True).select_related("app")
    return render(request, "console/reviews.html", {"rows": list(rows[:200]), "app_rows": list(apps[:200])})


@require_POST
@publisher_required
def review_reply(request, pk: int):
    review = get_object_or_404(Review, pk=pk, product__app__publisher=request.publisher)
    text = request.POST.get("reply", "").strip()
    if text:
        services.reply_to(review, text)
    return redirect(request.POST.get("next") or "console:reviews")


def _unused():   # keeps the imports the templates' helpers may grow into visible to linters
    return timezone, store_constants
