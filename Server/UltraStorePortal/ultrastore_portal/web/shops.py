"""The shops' public pages: each shop's home, browsing with its filters, a
product's page (the goods page with the buy box, the trade offer with its
tiers and the quote request, the watch page, the album, the book), a
seller's page (the store, the supplier, the channel, the artist, the
author), the basket and the checkout of several sellers at once, and what a
buyer does on a paid order: the download, the review, the return.

Version: 0.30.0 - the basket's checkout carries the affiliates' links
Version: 0.1.0
"""

from __future__ import annotations

from decimal import Decimal, InvalidOperation

from django import forms
from django.conf import settings
from django.contrib import messages
from django.core.paginator import Paginator
from django.db.models import Count, Q, Sum
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.http import require_POST

from ..billing import services as billing
from ..promote.decide import for_page as ads_for
from ..shops import constants, services
from ..shops.models import BasketLine, Checkout, Product, Track
from ..store import verification
from ..store.models import Publisher
from .pay import _own_order
from .utils import too_many

PAGE_SIZE = 24
SORTS = {"market": [("best", "Best sellers"), ("new", "New arrivals"), ("price", "Price: low to high"), ("price-desc", "Price: high to low"), ("rating", "Customer rating")],
         "trade": [("new", "Newest"), ("price", "Unit price: low to high"), ("moq", "Lowest minimum order"), ("rating", "Supplier rating")],
         "video": [("new", "Latest"), ("views", "Most viewed"), ("rating", "Best rated")],
         "music": [("new", "New releases"), ("views", "Most played"), ("rating", "Best rated")],
         "books": [("new", "New"), ("best", "Best selling"), ("rating", "Best rated"), ("price", "Price: low to high")]}


def shop_or_404(shop: str) -> str:
    if shop not in constants.SHOP_NAMES:
        raise Http404
    return shop


def live(shop: str):
    return Product.objects.in_shop(shop).prefetch_related("images", "tracks")


def product_or_404(shop: str, app_id: str) -> Product:
    product = get_object_or_404(Product.objects.select_related("app__publisher", "companion__app").prefetch_related("images", "tracks", "reviews__order"),
                                app__app_id=app_id, shop=shop_or_404(shop))
    if not product.live:
        raise Http404
    return product


def _decimal(value: str) -> Decimal | None:
    try:
        return Decimal(value) if value else None
    except InvalidOperation:
        return None


def search(shop: str, params) -> tuple[list, dict]:
    """The live products of a shop the parameters ask for, and the filters
    as the page shows them: q, genre, price_min, price_max, rating, delivery
    (free), condition, kind (music: album, podcast; books: ebook, audiobook;
    video: all, shorts), sort."""
    products = live(shop)
    q = (params.get("q") or "").strip()
    if q:
        for word in q.split()[:6]:
            products = products.filter(Q(app__name__icontains=word) | Q(app__summary__icontains=word) | Q(app__tags__icontains=word)
                                       | Q(creator__icontains=word) | Q(app__publisher__name__icontains=word))
    genre = (params.get("genre") or "").strip().lower()
    if genre in constants.GENRE_NAMES[shop]:
        products = products.filter(genre=genre)
    else:
        genre = ""
    price_min, price_max = _decimal(params.get("price_min", "")), _decimal(params.get("price_max", ""))
    if price_min is not None:
        products = products.filter(app__price__gte=price_min)
    if price_max is not None:
        products = products.filter(app__price__lte=price_max)
    rating = params.get("rating", "")
    if rating in ("4", "3", "2"):
        products = products.filter(rating_avg__gte=int(rating))
    else:
        rating = ""
    delivery = params.get("delivery", "")
    if delivery == "free" and shop == "market":
        products = products.filter(delivery_price=0)
    else:
        delivery = ""
    condition = params.get("condition", "")
    if condition in constants.CONDITION_NAMES and shop == "market":
        products = products.filter(condition=condition)
    else:
        condition = ""
    kind = params.get("kind", "")
    if kind in constants.KINDS_OF[shop]:
        products = products.filter(app__kind=kind)
    elif kind == "shorts" and shop == "video":
        products = products.filter(duration_seconds__gt=0, duration_seconds__lte=constants.SHORT_SECONDS)
    else:
        kind = ""
    sort = params.get("sort", "")
    if sort not in dict(SORTS[shop]):
        sort = SORTS[shop][0][0]
    order = {"best": ["-sold", "-rating_avg"], "new": ["-published_at"], "price": ["app__price"], "price-desc": ["-app__price"],
             "rating": ["-rating_avg", "-rating_count"], "views": ["-views"], "moq": ["min_order"]}[sort]
    products = products.order_by(*order, "app__name")
    filters = {"q": q, "genre": genre, "price_min": params.get("price_min", ""), "price_max": params.get("price_max", ""), "rating": rating,
               "delivery": delivery, "condition": condition, "kind": kind, "sort": sort}
    return products, filters


def genre_counts(shop: str) -> list[tuple[str, str, int]]:
    counts = {row["genre"]: row["n"] for row in live(shop).values("genre").annotate(n=Count("id"))}
    return [(g, name, counts.get(g, 0)) for g, name in constants.GENRES_OF[shop]]


def sellers_of(shop: str, limit: int = 8) -> list[dict]:
    """The sellers of a shop by what they sold: the top sellers, the
    channels, the artists, the suppliers."""
    rows = (live(shop).values("app__publisher").annotate(sold=Sum("sold"), n=Count("id"), views=Sum("views")).order_by("-sold", "-views")[:limit])
    publishers = {p.pk: p for p in Publisher.objects.filter(pk__in=[r["app__publisher"] for r in rows])}
    return [{"publisher": publishers[r["app__publisher"]], "sold": r["sold"] or 0, "count": r["n"], "views": r["views"] or 0} for r in rows]


def shop_context(shop: str, **more) -> dict:
    return {"shop": shop, "shop_name": constants.SHOP_NAMES[shop], "genres": genre_counts(shop), "genre_label": constants.GENRE_LABEL[shop],
            "creator_label": constants.CREATOR_LABEL[shop], "sorts": SORTS[shop], "kinds": [(k, constants.KIND_NAMES[k]) for k in constants.KINDS_OF[shop]],
            **more}


def home(request, shop: str):
    shop_or_404(shop)
    products = list(live(shop)[:400])
    today = timezone.localdate()
    featured = [p for p in products if p.app.featured]
    context = shop_context(shop, hero=featured[0] if featured else (products[0] if products else None), featured=featured[:8],
                           latest=products[:8], count=len(products), sellers=sellers_of(shop), ads=ads_for(constants.PLACEMENTS[shop]["home"]) if products else [])
    if shop == "market":
        context.update(deals=sorted([p for p in products if p.is_deal], key=lambda p: -p.deal_percent)[:8],
                       best=sorted(products, key=lambda p: (-p.sold, -float(p.rating_avg)))[:8])
    elif shop == "trade":
        context.update(samples=[p for p in products if p.samples][:8], verified=[s for s in context["sellers"] if (verification.mark_of(s["publisher"]) if settings.VERIFY else s["publisher"].vat_id)][:8])
    elif shop == "video":
        context.update(shorts=[p for p in products if p.is_short][:8], popular=sorted(products, key=lambda p: -p.views)[:8])
    elif shop == "music":
        albums = [p for p in products if p.kind == "album"]
        context.update(albums=albums[:8], charts=sorted(albums, key=lambda p: -p.views)[:10], podcasts=[p for p in products if p.kind == "podcast"][:8])
    elif shop == "books":
        pairs = [p for p in products if p.companion_id]
        context.update(month=next((p for p in featured if p.companion_id), featured[0] if featured else None),
                       series=[p for p in products if p.series][:8], both=pairs[:8], audiobooks=[p for p in products if p.kind == "audiobook"][:8])
    del today
    return render(request, f"shops/home_{shop}.html", context)


def browse(request, shop: str, genre: str = ""):
    shop_or_404(shop)
    params = request.GET.copy()
    if genre:
        if genre not in constants.GENRE_NAMES[shop]:
            raise Http404
        params["genre"] = genre
    products, filters = search(shop, params)
    paginator = Paginator(products, PAGE_SIZE)
    page = paginator.get_page(request.GET.get("page"))
    active = [(key, value) for key, value in filters.items() if value and key not in ("sort", "q")]
    return render(request, "shops/browse.html", shop_context(
        shop, page=page, filters=filters, active=active, count=paginator.count, q=filters["q"],
        ads=ads_for(constants.PLACEMENTS[shop]["search"], q=filters["q"], results=paginator.count, skip=[p.app.app_id for p in page.object_list]) if filters["q"]
        else ads_for(constants.PLACEMENTS[shop]["category"], category=filters["genre"], results=paginator.count, skip=[p.app.app_id for p in page.object_list])))


class QuoteForm(forms.Form):
    name = forms.CharField(max_length=120, label="Your name")
    company = forms.CharField(max_length=160, required=False)
    email = forms.EmailField()
    quantity = forms.IntegerField(min_value=1)
    message = forms.CharField(widget=forms.Textarea(attrs={"rows": 4}), required=False, label="What you need: the specification, the delivery, the terms")


def product(request, shop: str, app_id: str):
    item = product_or_404(shop, app_id)
    app = item.app
    more = list(live(shop).filter(app__publisher=app.publisher).exclude(pk=item.pk)[:8])
    similar = list(live(shop).filter(genre=item.genre).exclude(pk=item.pk).exclude(app__publisher=app.publisher)[:8]) if item.genre else []
    owned = _owned(request, item)
    context = shop_context(shop, product=item, app=app, more=more, similar=similar, reviews=list(item.reviews.select_related("order")[:20]),
                           rating_rows=item.rating_rows() if item.rating_count else [], owned=owned, can_buy=billing.selling() and not app.is_free and bool(app.price),
                           ads=ads_for(constants.PLACEMENTS[shop]["detail"], listing=app.app_id), chapters=item.chapter_list)
    if shop == "trade":
        form = QuoteForm(request.POST or None, initial={"quantity": item.min_order})
        if request.method == "POST" and form.is_valid():
            if too_many(request, "quote", 10, 3600):
                form.add_error(None, "Too many requests from this address. Try again later.")
            else:
                services.ask_quote(item, **form.cleaned_data)
                messages.success(request, f"Your request went to {app.publisher.name}; the answer comes to {form.cleaned_data['email']}.")
                return redirect(item.get_absolute_url())
        context["form"] = form
        context["tiers"] = item.tiers
    if shop in ("video", "music") and (app.is_free or owned):
        services.record_view(item)
    if shop == "video":
        context["up_next"] = (more + similar)[:10]
    return render(request, f"shops/product_{shop}.html", context)


def _owned(request, product: Product) -> bool:
    """Whether this visitor paid for the product: a paid order of it in the
    session, or on the account. Of goods and of a trade offer one buys
    another as often as one likes."""
    if product.app.is_free:
        return True
    if product.kind in ("goods", "offer"):
        return False
    ids = list(request.session.get("orders", {}).keys())
    query = Q(public_id__in=ids)
    if request.user.is_authenticated:
        query |= Q(buyer=request.user)
    from ..billing.models import Order
    return Order.objects.filter(query, app=product.app, status=Order.PAID).exists()


def sample(request, shop: str, app_id: str):
    """The sample everyone may have: counted as a view."""
    item = product_or_404(shop, app_id)
    if not item.sample:
        raise Http404
    services.record_view(item)
    return redirect(item.sample.url)


def play(request, shop: str, app_id: str, pk: int = 0):
    """The file itself, or one track: for a free product, or its buyer."""
    item = product_or_404(shop, app_id)
    if not _owned(request, item):
        raise Http404
    if pk:
        track = get_object_or_404(Track, pk=pk, product=item)
        if not track.file:
            raise Http404
        Track.objects.filter(pk=track.pk).update(plays=track.plays + 1)
        return redirect(track.file.url)
    if not item.file:
        raise Http404
    return redirect(item.file.url)


def seller(request, shop: str, slug: str):
    shop_or_404(shop)
    publisher = get_object_or_404(Publisher, slug=slug, state=Publisher.APPROVED, advertiser_only=False)
    products = live(shop).filter(app__publisher=publisher)
    sort = request.GET.get("sort", "new")
    kind = request.GET.get("kind", "")
    if kind in constants.KINDS_OF[shop]:
        products = products.filter(app__kind=kind)
    elif kind == "shorts" and shop == "video":
        products = products.filter(duration_seconds__gt=0, duration_seconds__lte=constants.SHORT_SECONDS)
    else:
        kind = ""
    products = products.order_by({"popular": "-views", "oldest": "published_at", "best": "-sold"}.get(sort, "-published_at"))
    totals = products.aggregate(views=Sum("views"), sold=Sum("sold"), n=Count("id"))
    return render(request, "shops/seller.html", shop_context(shop, publisher=publisher, products=list(products[:60]), sort=sort, kind=kind, totals=totals,
                                                             popular=list(live(shop).filter(app__publisher=publisher).order_by("-views")[:5])))


# ------------------------------------------------------------------- basket

def basket(request):
    found = services.basket_of(request)
    return render(request, "shops/basket.html", {"basket": found, "groups": found.groups() if found else [], "saved": found.saved_lines() if found else [],
                                                 "total": found.total() if found else Decimal("0"), "selling": billing.selling()})


@require_POST
def basket_add(request):
    app_id = request.POST.get("product", "")
    item = get_object_or_404(Product.objects.select_related("app__publisher"), app__app_id=app_id)
    try:
        quantity = max(1, int(request.POST.get("quantity", "1")))
    except ValueError:
        quantity = 1
    try:
        services.add_to_basket(request, item, quantity)
    except services.ShopError as refused:
        messages.error(request, refused.description)
        return redirect(item.get_absolute_url())
    messages.success(request, f"{item.app.name} is in your basket.")
    return redirect("shops:basket" if request.POST.get("then") == "basket" else item.get_absolute_url())


@require_POST
def basket_line(request, pk: int):
    found = services.basket_of(request)
    line = get_object_or_404(BasketLine, pk=pk, basket=found) if found else None
    if line is None:
        raise Http404
    action = request.POST.get("action", "set")
    if action == "remove":
        line.delete()
    elif action == "save":
        line.saved = True
        line.save(update_fields=["saved"])
    elif action == "move":
        line.saved = False
        line.save(update_fields=["saved"])
    else:
        try:
            services.set_quantity(line, int(request.POST.get("quantity", "1")))
        except ValueError:
            pass
    return redirect("shops:basket")


class CheckoutForm(forms.Form):
    email = forms.EmailField(label="Email for the receipt and the order")
    name = forms.CharField(max_length=120, required=False, label="Name")
    street = forms.CharField(max_length=200, required=False, label="Street and number")
    postcode = forms.CharField(max_length=20, required=False)
    city = forms.CharField(max_length=120, required=False)
    country = forms.ChoiceField(required=False)

    def __init__(self, *args, goods: bool = False, **kwargs):
        super().__init__(*args, **kwargs)
        from ..billing import tax
        countries = tax.countries() if tax.configured() else [(c, c) for c in ("DE", "AT", "CH", "FR", "NL", "BE", "IT", "ES", "PL", "GB", "US")]
        self.fields["country"].choices = [("", "---------")] + list(countries)
        self.fields["country"].initial = settings.SELLER_COUNTRY
        if goods:
            for name in ("name", "street", "postcode", "city", "country"):
                self.fields[name].required = True
        else:
            for name in ("name", "street", "postcode", "city"):
                del self.fields[name]


def checkout(request):
    found = services.basket_of(request)
    groups = found.groups() if found else []
    if not groups:
        return redirect("shops:basket")
    if not billing.selling():
        messages.error(request, "The store is not set up to sell yet.")
        return redirect("shops:basket")
    goods = any(l.product.kind == "goods" for g in groups for l in g["lines"])
    form = CheckoutForm(request.POST or None, goods=goods, initial={"email": request.user.email if request.user.is_authenticated else ""})
    if request.method == "POST" and form.is_valid():
        if too_many(request, "checkout", 30, 3600):
            form.add_error(None, "Too many orders from this address. Try again later.")
        else:
            from .affiliates import last_click, ref_for
            from .promote import clicked_token   # the advertisement a line's product was last reached through, for its order
            tokens = {line.product.app.app_id: clicked_token(request, line.product.app) for group in groups for line in group["lines"]}
            refs = {line.product.app.app_id: ref_for(request, line.product.app) for group in groups for line in group["lines"]}
            try:
                made = services.start_checkout(request, found, refs=refs, via=last_click(request), language=request.LANGUAGE_CODE if hasattr(request, "LANGUAGE_CODE") else "",
                                               promote={k: v for k, v in tokens.items() if v}, **form.cleaned_data)
            except services.ShopError as refused:
                form.add_error(None, refused.description)
            else:
                return redirect("pay:handoff", made.public_id)
    return render(request, "shops/checkout.html", {"form": form, "groups": groups, "total": found.total(), "goods": goods,
                                                   "currency": groups[0]["currency"]})


def checkout_page(request, public_id: str):
    """A basket's orders after the payment: one page for all of them."""
    made = get_object_or_404(Checkout, public_id=public_id)
    secret = request.GET.get("secret") or request.session.get("checkouts", {}).get(public_id)
    if secret != made.secret:
        raise Http404
    response = render(request, "shops/checkout_done.html", {"checkout": made, "orders": list(made.orders.select_related("app__publisher"))})
    response["Cache-Control"] = "no-store"
    return response


# ---------------------------------------------------- on a paid order

class ReviewForm(forms.Form):
    rating = forms.TypedChoiceField(choices=[(5, "5 - excellent"), (4, "4 - good"), (3, "3 - fair"), (2, "2 - poor"), (1, "1 - bad")], coerce=int)
    title = forms.CharField(max_length=120, required=False)
    text = forms.CharField(widget=forms.Textarea(attrs={"rows": 5}), required=False, label="Your review")
    name = forms.CharField(max_length=60, required=False, label="Sign as")
    finished = forms.BooleanField(required=False, label="I read, listened or watched to the end")


@require_POST
def order_review(request, public_id: str):
    order = _own_order(request, public_id)
    form = ReviewForm(request.POST)
    if form.is_valid():
        try:
            services.write_review(order, **form.cleaned_data)
        except services.ShopError as refused:
            messages.error(request, refused.description)
        else:
            messages.success(request, "Thank you for the review.")
    else:
        messages.error(request, "The review needs a rating.")
    return redirect(f"/orders/{order.public_id}/?secret={order.secret}")


def order_file(request, public_id: str, pk: int = 0):
    """What a paid order of a digital product gets: the file, or a track."""
    order = _own_order(request, public_id)
    if not order.is_paid or not order.is_product:
        raise Http404
    item = order.app.product
    if pk:
        track = get_object_or_404(Track, pk=pk, product=item)
        if not track.file:
            raise Http404
        return redirect(track.file.url)
    if not item.file:
        raise Http404
    return redirect(item.file.url)


@require_POST
def order_return(request, public_id: str):
    order = _own_order(request, public_id)
    delivery = getattr(order, "delivery", None)
    if delivery is None:
        raise Http404
    try:
        services.request_return(delivery, request.POST.get("reason", ""))
    except services.ShopError as refused:
        messages.error(request, refused.description)
    else:
        messages.success(request, f"{order.app.publisher.name} has your return request and will tell you where to send it.")
    return redirect(f"/orders/{order.public_id}/?secret={order.secret}")


def order_context(order) -> dict:
    """What the order page adds for a product (pay/order.html includes
    shops/_order_product.html)."""
    if not order.is_product:
        return {}
    item = order.app.product
    return {"product": item, "delivery": getattr(order, "delivery", None), "may_review": services.may_review(order),
            "review": getattr(order, "review", None), "review_form": ReviewForm(), "tracks": list(item.tracks.all()) if item.has_tracks else []}
