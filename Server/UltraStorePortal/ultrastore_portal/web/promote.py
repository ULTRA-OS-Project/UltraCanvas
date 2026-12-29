"""UltraAds, the pages (Docs/Research/UltraAdsDesignProposal.md, phase 1).

    The publisher's
      /console/apps/<id>/promote/   Promote: the shop's door - where, how much, how long
      /promote/                     every campaign, with what it cost and brought
      /promote/campaigns/<n>/       one campaign: its report, its settings, pause and end
      /promote/balance/             the balance, what went in, what was spent by day, paying in
      /promote/topup/<id>/...       the hand-off to the payment provider, and back
      /promote/campaigns/<n>/words/, bids/, report.csv   its search words, its offer per place, its report as a file

    Of a publisher's people an owner does everything here, Marketing runs
    the campaigns, Billing pays into the balance, and everyone else reads.

    Everyone's
      /promote/go/<token>/          a click on an advertisement: counted, then the listing
      /promote/why/<token>/         who paid for it and what it matched
      /promote/report/<token>/      Report this advertisement
      /promote/library/             every advertisement that runs or ran in the last year
      /promote/policy/              the advertising policy in force
      (/promote/places/, /promote/advertise/: direct_ads.py, with the operator's Ads to confirm)

    The operator's
      /operator/promote/            the placements and their prices, the settings, every
                                    campaign with its stop, clicks to credit, vouchers

Version: 0.9.0 - the operator's policy page
Version: 0.8.0 - an advertiser without a shop; a direct ad's campaign; the
                 operator opens a shop's places
Version: 0.7.0 - a top-up through any payment provider
Version: 0.6.0 - search words, offers by place, the policy, roles,
                 suggestions, the library, the report as CSV
Version: 0.5.0
"""

from __future__ import annotations

import csv
from decimal import Decimal, InvalidOperation
from functools import wraps

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.core.exceptions import PermissionDenied
from django.core.paginator import Paginator
from django.http import Http404, HttpResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_POST

from ..billing import services as billing
from ..billing import providers
from ..billing.providers import dummy
from ..promote import decide, direct, services
from ..promote.models import AREA_NAMES, AREAS, Campaign, Click, Keyword, LedgerEntry, Placement, PolicyAcceptance, PolicyVersion, TopUp, areas_of
from ..promote.policy_text import PREPARED
from ..store import constants as store_constants
from ..store.models import App, Publisher, Report
from ..store.services import membership_of
from .forms import ReportForm
from .pay import TEST_OUTCOMES, send_on
from .utils import client_address, operator_required, too_many


def promote_on(view):
    """Advertising is a switch (ULTRASTORE_PORTAL_PROMOTE): off, none of
    its pages exist."""
    @wraps(view)
    def wrapper(request, *args, **kwargs):
        if not services.enabled():
            raise Http404
        return view(request, *args, **kwargs)
    return wrapper


def member(view):
    """Advertising's pages: every member of a publisher reads them - of an
    advertiser without a shop too, and of a publisher whose application
    waits (Publisher.may_advertise). Somebody with neither is shown what
    there is to buy."""
    @wraps(view)
    @login_required
    def wrapper(request, *args, **kwargs):
        membership = membership_of(request.user)
        if membership is None:
            return redirect("promote:places")
        if not membership.publisher.may_advertise:
            return redirect("console:home")
        request.publisher, request.publisher_role = membership.publisher, membership.role
        return view(request, *args, **kwargs)
    return wrapper


def needs(request, what: str) -> None:
    """Changing something here is for the roles it belongs to."""
    if not services.may(request.publisher_role, what):
        raise PermissionDenied


# ------------------------------------------------------------------- the form

class CampaignForm(forms.Form):
    daily_budget = forms.DecimalField(label="Budget per day", min_value=Decimal("1.00"), max_digits=8, decimal_places=2,
                                      help_text="The most this campaign spends in a day. Spread over the day.")
    max_click = forms.DecimalField(label="The most to pay for a click", required=False, min_value=Decimal("0.01"), max_digits=6, decimal_places=2,
                                   help_text="Leave empty and the store bids for you, up to the budget. You never pay more than it took to be shown.")
    ends = forms.DateField(label="Runs until", required=False, widget=forms.DateInput(attrs={"type": "date"}),
                           help_text="Leave empty to run until you stop it.")
    total_budget = forms.DecimalField(label="Budget in all", required=False, min_value=Decimal("1.00"), max_digits=10, decimal_places=2,
                                      help_text="Leave empty for no limit but the daily one.")

    def __init__(self, *args, publisher: Publisher, campaign: Campaign | None = None, **kwargs):
        super().__init__(*args, **kwargs)
        self.publisher, self.campaign = publisher, campaign
        self.fields["daily_budget"].help_text += f" In {settings.PROMOTE_CURRENCY}."
        self.places: list[Placement] = []

    def clean_ends(self):
        ends = self.cleaned_data["ends"]
        if ends and ends < timezone.localdate():
            raise forms.ValidationError("A day that is still to come.")
        return ends

    def clean(self):
        data = super().clean()
        keys = self.data.getlist("places") if hasattr(self.data, "getlist") else list(self.data.get("places", []))
        self.places = list(Placement.objects.filter(key__in=keys))
        if "daily_budget" in data:
            try:
                services.check_campaign(self.publisher, self.places, data["daily_budget"], data.get("max_click"))
            except services.Refused as refused:
                raise forms.ValidationError(str(refused)) from None
        if data.get("total_budget") and data.get("daily_budget") and data["total_budget"] < data["daily_budget"]:
            self.add_error("total_budget", "At least one day's budget.")
        if services.policy_due(self.publisher) is not None and self.data.get("accept_policy") != "on":
            raise forms.ValidationError("Accept the advertising policy to go on.")
        return data


def where_list(ticked: set[str], areas: tuple[str, ...]) -> list[dict]:
    """The places of the shop a listing is sold in (a game's: the app store
    and the games shop), for the Promote page - an advertisement stays in
    its own shop (decided 2026-12-01): the open ones ticked as asked, what
    is not open listed too, with the reason, so the list is the same for
    everyone."""
    placements = [p for p in Placement.objects.all() if p.has_page]
    groups = []
    for key, name in AREAS:
        rows = [p for p in placements if p.area == key]
        if not rows or key not in areas:
            continue
        groups.append({
            "area": key, "name": name, "home": True, "open": any(p.is_open for p in rows),
            "rows": [{"placement": p, "ticked": p.key in ticked and p.is_open,
                      "reason": "" if p.is_open else ("Not open for advertisements yet." if p.state == Placement.PLANNED else "Switched off by the store for now.")}
                     for p in rows]})
    return groups


def _own_app(request, app_id: str) -> App:
    return get_object_or_404(App, app_id=app_id, publisher=request.publisher)


def _own_campaign(request, pk: int) -> Campaign:
    return get_object_or_404(Campaign.objects.select_related("app", "publisher", "direct"), pk=pk, publisher=request.publisher)


def _campaign_page(request, app: App, campaign: Campaign | None):
    """The Promote form: a new campaign for a listing, or one being changed."""
    balance = services.balance_of(request.publisher)
    initial = {"daily_budget": Decimal("5.00")}
    if campaign is not None:
        initial = {"daily_budget": campaign.daily_budget, "max_click": campaign.max_click, "ends": campaign.ends, "total_budget": campaign.total_budget}
    form = CampaignForm(request.POST or None, initial=initial, publisher=request.publisher, campaign=campaign)
    if request.method == "POST":
        needs(request, services.CAMPAIGNS)
        ticked = set(request.POST.getlist("places"))
    elif campaign is not None:
        ticked = set(campaign.placements.values_list("key", flat=True))
    else:   # every open place of the listing's own shop
        ticked = set(Placement.objects.filter(area__in=areas_of(app), state=Placement.OPEN).values_list("key", flat=True))
    if request.method == "POST" and form.is_valid():
        target = campaign or Campaign(publisher=request.publisher, app=app, name=app.name, created_by=request.user)
        for name in ("daily_budget", "max_click", "ends", "total_budget"):
            setattr(target, name, form.cleaned_data[name])
        try:
            services.save_campaign(target, form.places, request.user)
            services.accept_policy(request.publisher, request.user)
        except services.Refused as refused:
            form.add_error(None, str(refused))
        else:
            waits = target.look is not None and not target.look.confirmed
            messages.success(request, "Saved." if campaign else f"The ad for {app.name} is sent. Somebody at the store looks at it before it appears; we mail you then." if waits else
                             f"{app.name} is being promoted." + ("" if balance.amount > 0 else " It is shown as soon as there is a balance."))
            return redirect("promote:campaign", target.pk)
    return render(request, "promote/campaign_form.html", {
        "app": app, "campaign": campaign, "form": form, "groups": where_list(ticked, areas_of(app)), "balance": balance,
        "shop_name": " and the ".join(AREA_NAMES[area] for area in areas_of(app)), "is_product": app.kind not in store_constants.SOFTWARE,
        "currency": settings.PROMOTE_CURRENCY, "public": app.is_public and app.visibility == "listed" and app.kind in store_constants.SELLABLE_KINDS,
        "policy_due": services.policy_due(request.publisher), "may_change": services.may(request.publisher_role, services.CAMPAIGNS),
        "is_new": services.is_new(request.publisher), "new_cap": services.number("new_daily_cap"), "new_days": services.setting("new_days")})


@promote_on
@member
def promote_app(request, app_id: str):
    """The shop's door: Promote on a listing."""
    return _campaign_page(request, _own_app(request, app_id), None)


@promote_on
@member
def home(request):
    balance = services.balance_of(request.publisher)
    campaigns = list(Campaign.objects.filter(publisher=request.publisher).select_related("app", "publisher", "direct"))
    rows = []
    for campaign in campaigns:
        word, sentence = services.standing(campaign, balance.amount)
        rows.append({"campaign": campaign, "word": word, "sentence": sentence, "total": services.report([campaign])["total"]})
    return render(request, "promote/home.html", {
        "rows": rows, "balance": balance, "currency": settings.PROMOTE_CURRENCY, "report": services.report(campaigns),
        "policy_due": services.policy_due(request.publisher), "may_change": services.may(request.publisher_role, services.CAMPAIGNS),
        "publisher": request.publisher, "apps": request.publisher.apps.filter(kind__in=store_constants.SELLABLE_KINDS).order_by("name")})


@promote_on
@member
def campaign(request, pk: int):
    subject = _own_campaign(request, pk)
    balance = services.balance_of(request.publisher)
    word, sentence = services.standing(subject, balance.amount)
    bids = {bid.placement_id: bid.max_click for bid in subject.bids.all()}
    places = [{"place": place, "bid": bids.get(place.pk)} for place in sorted(subject.placements.all(), key=lambda p: list(AREA_NAMES).index(p.area))]
    words = list(subject.keywords.all())
    return render(request, "promote/campaign.html", {
        "campaign": subject, "app": subject.app, "ad": subject.direct if subject.is_direct else None, "look": subject.look, "word": word, "sentence": sentence, "report": services.report([subject]),
        "places": places, "balance": balance, "currency": settings.PROMOTE_CURRENCY, "may_change": services.may(request.publisher_role, services.CAMPAIGNS),
        "words": [w for w in words if not w.negative], "excluded": [w for w in words if w.negative], "matches": Keyword.MATCHES,
        "terms": services.terms_report(subject), "suggestions": services.suggestions(subject, balance.amount),
        "lists": services.lists_of(subject.direct) if subject.is_direct else "", "open_for_words": subject.placements.filter(page=Placement.SEARCH).exists()})


@promote_on
@require_POST
@member
def campaign_words(request, pk: int):
    """A search word added, or taken away."""
    needs(request, services.CAMPAIGNS)
    subject = _own_campaign(request, pk)
    try:
        if request.POST.get("remove"):
            services.remove_keyword(subject, request.POST["remove"], request.user)
        else:
            services.add_keyword(subject, request.POST.get("text", ""), request.POST.get("match", Keyword.BROAD), request.POST.get("negative") == "1", request.user)
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("promote:campaign", subject.pk)


@promote_on
@require_POST
@member
def campaign_bids(request, pk: int):
    """The most to pay for a click, place by place."""
    needs(request, services.CAMPAIGNS)
    subject = _own_campaign(request, pk)
    offers = {}
    for place in subject.placements.all():
        text = request.POST.get("bid-" + place.key, "").strip()
        amount = _decimal(text) if text else None
        if text and (amount is None or amount <= 0):
            messages.error(request, f"\"{text}\" is not an amount.")
            return redirect("promote:campaign", subject.pk)
        offers[place.key] = amount
    try:
        services.set_bids(subject, offers, request.user)
        messages.success(request, "Saved.")
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("promote:campaign", subject.pk)


@promote_on
@member
def campaign_csv(request, pk: int):
    """A campaign's report as a file a spreadsheet opens: by day, by place,
    or what was searched."""
    subject = _own_campaign(request, pk)
    what = request.GET.get("what", "days")
    if what not in ("days", "places", "terms"):
        raise Http404
    response = HttpResponse(content_type="text/csv; charset=utf-8")
    response["Content-Disposition"] = f'attachment; filename="campaign-{subject.pk}-{what}.csv"'
    response.write("\ufeff")   # so that a spreadsheet reads the file as UTF-8
    csv.writer(response).writerows(services.report_csv(subject, what))
    return response


@promote_on
@member
def campaign_edit(request, pk: int):
    subject = _own_campaign(request, pk)
    if subject.state == Campaign.ENDED:
        messages.error(request, "An ended campaign stays ended. Start a new one.")
        return redirect("promote:campaign", subject.pk)
    if subject.is_direct:
        return redirect("promote:direct_edit", subject.pk)
    return _campaign_page(request, subject.app, subject)


@promote_on
@require_POST
@member
def campaign_state(request, pk: int, state: str):
    needs(request, services.CAMPAIGNS)
    subject = _own_campaign(request, pk)
    try:
        services.set_state(subject, {"pause": Campaign.PAUSED, "resume": Campaign.ACTIVE, "end": Campaign.ENDED}.get(state, ""), request.user)
    except services.Refused as refused:
        messages.error(request, str(refused))
    return redirect("promote:campaign", subject.pk)


# -------------------------------------------------------------------- balance

class TopUpForm(forms.Form):
    amount = forms.DecimalField(label="Amount", max_digits=8, decimal_places=2, min_value=Decimal("1.00"))


@promote_on
@member
def balance(request):
    possible, why_not = services.topups_open()
    form = TopUpForm(request.POST or None, initial={"amount": services.number("min_topup")})
    if request.method == "POST":
        needs(request, services.MONEY)
    if request.method == "POST" and form.is_valid():
        try:
            made = services.open_topup(request.publisher, form.cleaned_data["amount"], request.user)
        except services.Refused as refused:
            form.add_error("amount", str(refused))
        else:
            return redirect("promote:topup", made.public_id)
    return render(request, "promote/balance.html", {
        "balance": services.balance_of(request.publisher), "currency": settings.PROMOTE_CURRENCY, "form": form, "possible": possible, "why_not": why_not,
        "entries": LedgerEntry.objects.filter(publisher=request.publisher)[:50], "spent": services.spent_by_day(request.publisher),
        "may_pay": services.may(request.publisher_role, services.MONEY),
        "min_topup": services.number("min_topup")})


def _own_topup(request, public_id: str) -> TopUp:
    return get_object_or_404(TopUp, public_id=public_id, publisher=request.publisher)


@promote_on
@member
def topup(request, public_id: str):
    """The page that sends the publisher on to the payment provider."""
    needs(request, services.MONEY)
    made = _own_topup(request, public_id)
    if made.status == TopUp.PAID:
        return redirect("promote:balance")
    provider = providers.current()
    if provider is None or not provider.configured:
        messages.error(request, services.topups_open()[1] or "The store's payment provider is not set up.")
        return redirect("promote:balance")
    if made.provider != provider.key:   # opened before the store changed its provider
        made.provider = provider.key
        made.save(update_fields=["provider"])
    if provider.key == "test":
        return render(request, "promote/topup_test.html", {"topup": made, "amount": services.money(made.amount)})
    return send_on(request, provider, services.topup_purchase(made), "Advertising balance")


@promote_on
@require_POST
@member
def topup_test(request, public_id: str):
    """The test provider's button: the report a provider would send,
    through the code every provider's goes through."""
    if settings.PAYMENT_PROVIDER != "test":
        raise Http404
    needs(request, services.MONEY)
    made = _own_topup(request, public_id)
    kind = TEST_OUTCOMES.get(request.POST.get("outcome", "paid"), dummy.Report.CANCELLED)
    try:
        billing.apply(dummy.report(kind, made.public_id, made.amount, made.currency))
    except billing.BillingError as refused:
        messages.error(request, refused.description)
    return redirect("promote:topup_return", public_id)


@promote_on
@member
def topup_return(request, public_id: str):
    """Where the provider sends the publisher back. It proves nothing: the
    balance grew when the provider's own report said so."""
    made = _own_topup(request, public_id)
    if made.status == TopUp.PAID:
        messages.success(request, f"{services.money(made.amount)} {made.currency} are in your balance. Receipt no. {made.receipt_no}.")
    elif made.status == TopUp.OPEN:
        messages.info(request, "The payment is being confirmed. The balance grows as soon as the confirmation arrives.")
    else:
        messages.warning(request, "Nothing was paid in.")
    return redirect("promote:balance")


@promote_on
@member
def topup_cancel(request, public_id: str):
    made = _own_topup(request, public_id)
    if made.status == TopUp.OPEN:
        made.status = TopUp.CANCELLED
        made.save(update_fields=["status"])
    messages.info(request, "Nothing was charged.")
    return redirect("promote:balance")


# ------------------------------------------------------------- everyone's pages

CLICK = "promote_click"


@never_cache
def go(request, token: str):
    """A click on an advertisement on one of the store's pages: counted,
    kept in this browser's session for the order that may follow, then the
    listing - or, for a direct ad, where it leads: the one address the
    store sends anybody to that is not its own, and only while what the
    operator confirmed is what it is. A link that is no advertisement's (or
    an old one) is the store's front page."""
    data = services.read_token(token)
    campaign = Campaign.objects.select_related("app", "publisher", "direct").filter(pk=data["c"]).first() if data and services.enabled() else None
    if campaign is None:
        return redirect("store:home")
    if campaign.is_direct and not campaign.direct.may_open:
        messages.info(request, "This advertisement is not shown any more.")
        return redirect("store:home")
    click = services.clicked(token, address=client_address(request), own=services.is_own(request.user, campaign.publisher))
    if campaign.is_direct:
        return redirect(campaign.direct.link)
    if click is not None and click.valid:
        request.session[CLICK] = {"token": token, "app": campaign.app.app_id}
    return redirect(campaign.app)


def clicked_token(request, app: App) -> str:
    """The token of the advertisement for this listing that this browser
    last clicked, if any."""
    kept = request.session.get(CLICK) or {}
    return kept.get("token", "") if kept.get("app") == app.app_id else ""


def _ad(token: str):
    data = services.read_token(token, max_age=30 * 24 * 3600)
    if data is None or not services.enabled():
        raise Http404
    campaign = get_object_or_404(Campaign.objects.select_related("app", "publisher", "direct"), pk=data["c"])
    placement = get_object_or_404(Placement, key=data["p"])
    return data, campaign, placement


def why(request, token: str):
    data, campaign, placement = _ad(token)
    return render(request, "promote/why.html", {
        "campaign": campaign, "app": campaign.app, "ad": campaign.direct if campaign.is_direct else None, "inside": campaign.is_direct and campaign.direct.may_open and direct.inside(campaign.direct),
        "placement": placement, "token": token, "reasons": decide.explain(placement, data.get("w") or {})})


def report_ad(request, token: str):
    data, campaign, placement = _ad(token)
    form = ReportForm(request.POST or None)
    if request.method == "POST" and form.is_valid():
        if too_many(request, "report", 10, 3600):
            form.add_error(None, "Too many reports from this address. Try again later.")
        else:
            Report.objects.create(target_kind="ad", target=f"campaign {campaign.pk}: {campaign.what} in {placement.key}"[:200], **form.cleaned_data)
            messages.success(request, "Thank you. The report is with the store's operator.")
            return redirect("store:home" if campaign.is_direct else campaign.app)
    return render(request, "form_page.html", {
        "form": form, "title": f"Report the advertisement for {campaign.what if campaign.is_direct else campaign.app.name}", "submit": "Send the report",
        "lead": "The report goes to the store's operator. The advertiser sees the report, never who sent it."})


@promote_on
def library(request):
    """Every advertisement that runs or ran in the last year, for anyone:
    what was promoted, who paid, when, where and for which searches."""
    rows = services.library()
    q = (request.GET.get("q") or "").strip().lower()
    if q:
        rows = [row for row in rows if q in row["name"].lower() or q in row["publisher"].name.lower()]
    return render(request, "promote/library.html", {"page": Paginator(rows, 50).get_page(request.GET.get("page")), "q": q, "count": len(rows)})


@promote_on
def policy(request):
    return render(request, "promote/policy.html", {"policy": PolicyVersion.current()})


# ---------------------------------------------------------------- the operator's

@operator_required(to="programmes.manage")
def operator_policy(request):
    """The advertising policy, written and put in force. The first time the
    form holds the text prepared for this store (promote/policy_text.py),
    for the operator to read, change and answer for."""
    current = PolicyVersion.current()
    text, changes = request.POST.get("text", ""), request.POST.get("changes", "")
    if request.method == "POST":
        try:
            made = services.put_policy_in_force(text, changes, request.user)
            messages.success(request, f"Version {made.version} is in force. Advertisers accept it where they send or change an ad.")
            return redirect("operator:policy")
        except services.Refused as refused:
            messages.error(request, str(refused))
    accepted = PolicyAcceptance.objects.filter(version=current.version).count() if current else 0
    return render(request, "promote/operator_policy.html", {
        "current": current, "text": text or (current.text if current else PREPARED), "changes": changes, "accepted": accepted,
        "waiting": Campaign.objects.filter(state=Campaign.ACTIVE).values("publisher").distinct().count()})

def _decimal(text: str) -> Decimal | None:
    try:
        value = Decimal((text or "").strip())
    except InvalidOperation:
        return None
    return value if value.is_finite() else None


def placement_groups() -> list[dict]:
    """The operator's table of places, by shop, each with how many of its
    places wait to be opened."""
    placements, groups = list(Placement.objects.all()), []
    for area, name in AREAS:
        rows = [p for p in placements if p.area == area]
        if rows:
            groups.append({"area": area, "name": name, "rows": rows, "waiting": sum(1 for p in rows if p.state == Placement.PLANNED and p.has_page)})
    return groups


@operator_required(to="programmes.manage")
def operator_home(request):
    if request.method == "POST":
        try:
            _operator_action(request)
        except services.Refused as refused:
            messages.error(request, str(refused))
        return redirect("operator:promote")
    return render(request, "promote/operator.html", {
        "enabled": services.enabled(), "topups": services.topups_open(), "currency": settings.PROMOTE_CURRENCY,
        "placement_groups": placement_groups(), "settings_rows": [(name, services.setting(name), default) for name, default in services.DEFAULTS.items()],
        "campaigns": Campaign.objects.select_related("app", "publisher", "direct")[:200], "clicks": Click.objects.select_related("campaign__publisher", "placement")[:50],
        "revenue": services.revenue(), "publishers": Publisher.objects.filter(state__in=Publisher.ADVERTISING), "policy": PolicyVersion.current()})


def _operator_action(request) -> None:
    action, user = request.POST.get("action", ""), request.user
    if action == "placement":
        placement = get_object_or_404(Placement, pk=request.POST.get("placement"))
        services.set_placement(placement, _decimal(request.POST.get("floor", "")), request.POST.get("slots", ""), request.POST.get("state", ""), user)
        messages.success(request, f"{placement}: saved.")
    elif action == "open_area":
        opened = services.open_area(request.POST.get("area", ""), user)
        messages.success(request, f"{opened[0].area_name}: {len(opened)} place{'s are' if len(opened) != 1 else ' is'} open.")
    elif action == "setting":
        services.set_setting(request.POST.get("name", ""), request.POST.get("value", "").strip(), user)
        messages.success(request, "Saved.")
    elif action in ("stop", "release"):
        subject = get_object_or_404(Campaign, pk=request.POST.get("campaign"))
        services.stop(subject, user, action == "stop", request.POST.get("reason", ""))
        messages.success(request, f"{subject.name}: {'stopped' if action == 'stop' else 'released'}.")
    elif action == "credit":
        services.invalidate(get_object_or_404(Click.objects.select_related("campaign__publisher"), pk=request.POST.get("click")), user)
        messages.success(request, "The click's price went back to the balance.")
    elif action == "voucher":
        publisher = get_object_or_404(Publisher, slug=request.POST.get("publisher", ""))
        amount = _decimal(request.POST.get("amount", ""))
        if amount is None or amount <= 0 or amount > 10000:
            raise services.Refused("A voucher is an amount of money.")
        services.credit(publisher, LedgerEntry.VOUCHER, amount, request.POST.get("note", "").strip() or "A voucher from the store", user)
        messages.success(request, f"{services.money(amount)} {settings.PROMOTE_CURRENCY} are in the balance of {publisher.name}.")
    else:
        raise services.Refused("Nothing was chosen.")
