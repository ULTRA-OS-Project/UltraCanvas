"""Direct ads, the pages (promote/direct.py has the rules).

    Everyone's
      /promote/places/              the two ways to advertise, and what a click costs where
      /promote/advertise/           the form behind every "Advertise here": the ad, the shops, the
                                    budget; a person without a publisher account gives a name and
                                    an address with it (?shop= and ?list= tick where they came from)
      /promote/campaigns/<n>/ad/    the same form for one that was sent

    The operator's
      /operator/promote/ads/        what waits, the longest waiting first, and one of them opened:
                                    its card, the facts, what the portal could tell, the decision
      /operator/promote/ads/<n>/    one of them, by its campaign's number

Version: 0.2.0 - Ads to confirm holds products' too
"""

from __future__ import annotations

from decimal import Decimal

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.db import transaction
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone

from ..promote import direct, listing_ads, services
from ..promote.models import AREAS, Campaign, CampaignReview, DirectAd, Placement, PolicyVersion
from ..store.models import Publisher
from ..store.services import membership_of
from .forms import check_image
from .promote import member, needs, promote_on
from .take_part import publish_offer
from .utils import operator_required, too_many


# ------------------------------------------------------------------- the form

class DirectAdForm(forms.Form):
    """What an advertiser fills in. The shops and their lists are boxes of
    the page's own (`shops`, `lists`), read here."""

    ADVERTISER = ("advertiser", "website", "email")

    headline = forms.CharField(max_length=DirectAd.HEADLINE, help_text="No prices and no ratings: the page it leads to has them.",
                               widget=forms.TextInput(attrs={"data-count": "", "autocomplete": "off"}))
    text = forms.CharField(max_length=DirectAd.TEXT, widget=forms.TextInput(attrs={"data-count": "", "autocomplete": "off"}))
    link = forms.URLField(label="Where it leads", max_length=500, assume_scheme="https", help_text="Your website, or a page in an ULTRA OS shop.",
                          widget=forms.TextInput(attrs={"inputmode": "url", "placeholder": "https://", "autocomplete": "off"}))
    image = forms.ImageField(label="Picture", help_text=f"{DirectAd.WIDTH} x {DirectAd.HEIGHT}, or larger in that shape. PNG, JPEG or WebP.",
                             widget=forms.FileInput(attrs={"accept": "image/png,image/jpeg,image/webp"}))
    daily_budget = forms.DecimalField(min_value=Decimal("1.00"), max_digits=8, decimal_places=2)
    starts = forms.DateField(label="From", widget=forms.DateInput(attrs={"type": "date"}))
    ends = forms.DateField(label="Until", required=False, widget=forms.DateInput(attrs={"type": "date"}), help_text="Empty: until you stop it.")
    advertiser = forms.CharField(label="Name", max_length=120, help_text="Who pays for the ad. Everybody can read it.")
    website = forms.URLField(label="Website", required=False, assume_scheme="https", widget=forms.TextInput(attrs={"inputmode": "url", "placeholder": "https://"}))
    email = forms.EmailField(label="Email", help_text="Where we write to you. It is not shown.")

    def __init__(self, *args, publisher: Publisher | None, ad: DirectAd | None = None, **kwargs):
        super().__init__(*args, **kwargs)
        self.publisher, self.ad = publisher, ad
        self.fields["daily_budget"].label = f"{settings.PROMOTE_CURRENCY} a day"
        if ad is not None:
            self.fields["image"].required = False
            self.fields["image"].help_text += " Choose one only to replace it."
        if publisher is not None:
            for name in self.ADVERTISER:
                del self.fields[name]

    @property
    def shops(self) -> list[str]:
        known = {area for area, _ in AREAS}
        return [area for area in dict.fromkeys(self.data.getlist("shops")) if area in known] if self.is_bound else []

    @property
    def lists(self) -> dict[str, list[str]]:
        """The lists ticked, by shop; one that does not exist is not one."""
        from ..promote.decide import list_names
        out: dict[str, list[str]] = {}
        for value in self.data.getlist("lists") if self.is_bound else []:
            area, _, key = value.partition(":")
            if area in self.shops and key in list_names(area):
                out.setdefault(area, []).append(key)
        return out

    def _refused(self, check, value):
        try:
            return check(value)
        except services.Refused as refused:
            raise forms.ValidationError(str(refused)) from None

    def clean_headline(self):
        value = " ".join(self.cleaned_data["headline"].split())
        if found := direct.price_in(value):
            raise forms.ValidationError(f"No price and no rating in a headline: \"{found}\".")
        return value

    def clean_text(self):
        return " ".join(self.cleaned_data["text"].split())

    def clean_link(self):
        return self._refused(direct.check_link, self.cleaned_data["link"])

    def clean_image(self):
        upload = check_image(self.cleaned_data.get("image"))
        if upload and hasattr(upload, "image"):
            self._refused(lambda size: direct.check_picture_size(*size), upload.image.size)
        return upload

    def clean_starts(self):
        starts = self.cleaned_data["starts"]
        if starts < timezone.localdate() and not (self.ad and self.ad.campaign.starts == starts):
            raise forms.ValidationError("Today, or a day that is still to come.")
        return starts

    def clean(self):
        data = super().clean()
        if data.get("ends") and data["ends"] < max(data.get("starts") or timezone.localdate(), timezone.localdate()):
            self.add_error("ends", "Not before the day it starts, and not before today.")
        if policy_to_accept(self.publisher) is not None and self.data.get("accept_policy") != "on":
            raise forms.ValidationError("Accept the advertising policy to go on.")
        return data


def policy_to_accept(publisher: Publisher | None) -> PolicyVersion | None:
    return PolicyVersion.current() if publisher is None else services.policy_due(publisher)


def _shop_rows(ticked: list[str], lists: dict) -> list[dict]:
    """The shops of the form, each with its price and its lists. One that
    has no open place is listed with the reason, as on the Promote page."""
    rows = direct.shops()
    for row in rows:
        chosen = lists.get(row["area"]) or []
        row["ticked"] = row["area"] in ticked and row["open"]
        row["rows"] = [{"key": f"{row['area']}:{key}", "name": name, "ticked": key in chosen} for key, name in row["lists"]]
        row["narrowed"] = bool(chosen)
    return rows


def _page(request, publisher: Publisher | None, ad: DirectAd | None):
    campaign = ad.campaign if ad else None
    if ad:
        initial = {"headline": ad.headline, "text": ad.text, "link": ad.link, "daily_budget": campaign.daily_budget, "starts": campaign.starts.isoformat(),
                   "ends": campaign.ends.isoformat() if campaign.ends else ""}
        ticked, lists = ad.shops, ad.lists
    else:
        initial = {"daily_budget": Decimal("5.00"), "starts": timezone.localdate().isoformat(), "email": request.user.email}
        shop, listed = request.GET.get("shop", ""), request.GET.get("list", "")
        ticked, lists = [shop], {shop: [listed]} if listed else {}
    form = DirectAdForm(request.POST or None, request.FILES or None, initial=initial, publisher=publisher, ad=ad)
    if request.method == "POST":
        ticked, lists = form.shops, form.lists
        if form.is_valid():
            if ad is None and too_many(request, "direct-ad", 20, 3600):
                form.add_error(None, "Too many ads from this address. Try again later.")
            elif (made := _save(request, form, publisher, ad)) is not None:
                if made.state == DirectAd.WAITING:
                    messages.success(request, "Sent. We mail you as soon as somebody has looked at it.")
                else:
                    messages.success(request, "Saved.")
                return redirect("promote:campaign", made.campaign_id)
    data = form.data if form.is_bound else initial
    preview = DirectAd(headline=str(data.get("headline") or "")[:DirectAd.HEADLINE], text=str(data.get("text") or "")[:DirectAd.TEXT], link=str(data.get("link") or ""),
                       image=ad.image if ad else "", variants=ad.variants if ad else {})
    return render(request, "promote/advertise.html", {
        "form": form, "ad": ad, "campaign": campaign, "publisher": publisher, "rows": _shop_rows(ticked, lists), "preview": preview,
        "currency": settings.PROMOTE_CURRENCY, "policy_due": policy_to_accept(publisher), "offer": publish_offer("store"),
        "is_new": publisher is None or services.is_new(publisher), "new_cap": services.number("new_daily_cap"), "new_days": services.setting("new_days"),
        "choose_again": request.method == "POST" and bool(request.FILES), "empty_balance": publisher is not None and services.balance_of(publisher).amount <= 0})


def _save(request, form: DirectAdForm, publisher: Publisher | None, ad: DirectAd | None) -> DirectAd | None:
    """What the form holds, saved - the advertiser with it, when it is a
    first ad. None: refused, and the form says why."""
    data = form.cleaned_data
    try:
        with transaction.atomic():
            if publisher is None:
                publisher = direct.advertiser_for(request.user, name=data["advertiser"], website=data["website"], email=data["email"])
            services.accept_policy(publisher, request.user)
            campaign = ad.campaign if ad else Campaign(publisher=publisher, created_by=request.user)
            campaign.daily_budget, campaign.starts, campaign.ends = data["daily_budget"], data["starts"], data["ends"]
            subject = ad or DirectAd()
            subject.headline, subject.text, subject.link, subject.lists = data["headline"], data["text"], data["link"], form.lists
            if data.get("image"):
                subject.image = data["image"]
            return direct.save(campaign, subject, form.shops, request.user)
    except services.Refused as refused:
        form.add_error(None, str(refused))
        return None


# ------------------------------------------------------------- everyone's pages

@promote_on
def places(request):
    """What advertising here is and costs, for anybody, signed in or not."""
    by_area = {area: {} for area, _ in AREAS}
    for place in Placement.objects.all():
        if place.is_open and place.has_page:
            by_area[place.area].setdefault(place.page, place)
    return render(request, "promote/places.html", {
        "rows": [{"name": name, **{page: by_area[area].get(page) for page in ("home", "category", "search", "detail")}, "open": bool(by_area[area])} for area, name in AREAS],
        "currency": settings.PROMOTE_CURRENCY, "topups": services.topups_open(), "policy": PolicyVersion.current(), "offer": publish_offer("store")})


@promote_on
@login_required
def advertise(request):
    membership = membership_of(request.user)
    publisher = membership.publisher if membership else None
    if publisher is not None:
        if not publisher.may_advertise:
            return redirect("console:home")
        if not services.may(membership.role, services.CAMPAIGNS):
            messages.error(request, "Starting and changing campaigns is for the publisher's owner and its Marketing members.")
            return redirect("promote:home")
    return _page(request, publisher, None)


@promote_on
@member
def change(request, pk: int):
    needs(request, services.CAMPAIGNS)
    ad = get_object_or_404(DirectAd.objects.select_related("campaign__publisher"), campaign_id=pk, campaign__publisher=request.publisher)
    if ad.campaign.state == Campaign.ENDED or ad.state == DirectAd.REFUSED:
        messages.error(request, "This one has ended. Send a new one.")
        return redirect("promote:campaign", pk)
    return _page(request, request.publisher, ad)


# ---------------------------------------------------------------- the operator's

@operator_required(to="programmes.manage")
def operator_ads(request, pk: int | None = None):
    """Ads to confirm: the direct ads and the products' (listing_ads.py),
    in one queue. A decision names the version that was on the page: what
    the advertiser changed meanwhile is looked at again."""
    subject = None
    if pk is not None:
        campaign = get_object_or_404(Campaign.objects.select_related("publisher", "app__product", "direct", "review"), pk=pk)
        subject = campaign.direct if campaign.is_direct else campaign.look
        if subject is None:
            raise Http404   # an app's own: its releases are reviewed
    rules = direct if isinstance(subject, DirectAd) else listing_ads
    if request.method == "POST" and subject is not None:
        try:
            decided = rules.decide(subject, request.user, request.POST.get("action", ""), request.POST.get("message", ""), request.POST.get("version", ""))
        except services.Refused as refused:
            messages.error(request, str(refused))
            return redirect("operator:ad", pk)
        messages.success(request, f"\"{decided.headline}\": {decided.get_state_display().lower()}. {_after(decided)}")
        return redirect("operator:ads")
    queue = sorted([*direct.waiting(), *listing_ads.waiting()], key=lambda ad: ad.sent_at)
    if subject is None and queue:
        subject = queue[0]
    context = {"queue": queue, "ad": subject, "currency": settings.PROMOTE_CURRENCY}
    if subject is not None:
        campaign, is_direct = subject.campaign, isinstance(subject, DirectAd)
        rules = direct if is_direct else listing_ads
        word, sentence = services.standing(campaign, services.balance_of(campaign.publisher).amount)
        context.update(campaign=campaign, publisher=campaign.publisher, balance=services.balance_of(campaign.publisher), checks=rules.checks(subject), app=campaign.app,
                       lists=services.lists_of(subject) if is_direct else "", closed=direct.missing_in(subject) if is_direct else [],
                       places=[p for p in campaign.placements.all()] if not is_direct else [], open=subject.state == DirectAd.WAITING and campaign.state != Campaign.ENDED,
                       word=word, sentence=sentence)
    return render(request, "promote/operator_ads.html", context)


def _after(ad: DirectAd | CampaignReview) -> str:
    """What happens now, said to the operator who decided."""
    if ad.state == DirectAd.CONFIRMED:
        word, sentence = services.standing(ad.campaign, services.balance_of(ad.campaign.publisher).amount)
        return "It appears by itself." if word == "running" else f"It is not shown yet: {sentence}"
    return "The advertiser reads your message" + (", and sends it again." if ad.state == DirectAd.CHANGE else "; nothing was charged.")
