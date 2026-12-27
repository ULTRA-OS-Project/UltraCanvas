"""UltraAffiliates: the affiliate's own pages, the links, the publisher's
boosts and the operator's review, block, ban and payouts
(affiliates/services.py has the rules).

Every page here is a 404 while ULTRASTORE_PORTAL_AFFILIATES is not 1.

Version: 0.14.0 - a Skrill address is asked for only while the store has a Skrill account
Version: 0.13.0 - the affiliate's numbers for a period, by week, by campaign
                  and by product; the statement as CSV and the payout's
                  document; a QR code's colour and caption; the Skrill
                  address; the publisher's report of an affiliate; the
                  operator's reports, a ban's settlement, paying through
                  Skrill, the risk score
Version: 0.12.0 - the holdback in the statistics; the payouts, made for a
                  day and marked paid, and an affiliate's statement; a
                  link's QR code as a picture, and the page that makes a
                  link with its campaign and its code

Version: 0.11.0 - the last link a browser followed (for the binding), and
                  an affiliate's customers by number
Version: 0.10.0
"""

from __future__ import annotations

import datetime as dt
import re
from decimal import ROUND_HALF_UP, Decimal
from functools import wraps
from urllib.parse import quote, urlencode

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.core.exceptions import ValidationError
from django.core.paginator import Paginator
from django.db.models import Count, Q, Sum
from django.http import Http404, HttpResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.http import require_GET, require_POST

from .. import qr
from ..affiliates import documents, services, stats, texts
from ..affiliates.models import RISK_FLAG, AffiliatePayout, AffiliateProfile, AffiliateReport, Binding, Boost, Click, Commission, Sanction
from ..billing import tax
from ..store import constants
from ..store.models import App, PublisherMember
from .utils import operator_required, publisher_required, too_many

CENT = Decimal("0.01")


def _cents(rows, *names) -> list[dict]:
    """A database's sums as amounts: SQLite hands a sum back as a float
    with its tail, MySQL with the column's places - two places, always."""
    out = []
    for row in rows:
        row = dict(row)
        for name in names:
            row[name] = Decimal(str(row[name] or 0)).quantize(CENT, rounding=ROUND_HALF_UP)
        out.append(row)
    return out


CLICKS = "affiliate_clicks"       # the session's {app id or "": token}: the links this browser followed
LAST = "affiliate_last"           # the token of the last of them, whatever it led to: what a binding goes by
RECRUITER = "affiliate_recruiter"  # the handle whose recruiting link this browser followed


def affiliates_on(view):
    @wraps(view)
    def wrapper(request, *args, **kwargs):
        if not services.enabled():
            raise Http404
        return view(request, *args, **kwargs)
    return wrapper


# ----------------------------------------------------------------- the links

@require_GET
@affiliates_on
def go(request, handle: str, app_id: str = ""):
    """/r/<handle>/ and /r/<handle>/<app>/: the affiliate is noted, and the
    visitor goes on to the shop or the product. Only a person following a
    link counts: a page fetched as a picture, a script or a frame does not."""
    app = App.objects.public().filter(app_id=app_id).first() if app_id else None
    target = app.get_absolute_url() if app else "/"
    if app_id and app is None:
        raise Http404
    fetched_as = request.headers.get("Sec-Fetch-Dest", "document")
    profile = AffiliateProfile.objects.filter(handle__iexact=handle, state=AffiliateProfile.ACTIVE).first()
    if profile is not None and fetched_as == "document" and not too_many(request, "affiliate-click", 60, 3600):
        click = services.record_click(profile, app, request.GET.get("s", ""))
        kept = request.session.get(CLICKS) or {}
        kept[app.app_id if app else ""] = click.token
        request.session[CLICKS] = kept
        request.session[LAST] = click.token
    return redirect(target)


def ref_for(request, app: App) -> str:
    """The token of the affiliate's link to this product that this browser
    last followed, if any (the buy page sends it with the order)."""
    return (request.session.get(CLICKS) or {}).get(app.app_id, "") if services.enabled() else ""


def last_click(request) -> str:
    """The token of the last affiliate's link this browser followed, to a
    product or to the shop: a new customer is bound by it."""
    return request.session.get(LAST, "") if services.enabled() else ""


@require_GET
@affiliates_on
def join(request, handle: str):
    """A recruiting link: whoever follows it and becomes an affiliate has
    this affiliate as superaffiliate."""
    if AffiliateProfile.objects.filter(handle__iexact=handle, state=AffiliateProfile.ACTIVE).exists():
        request.session[RECRUITER] = handle
    return redirect("affiliate:home")


# ------------------------------------------------------ the affiliate's pages

class PaidByForm(forms.ModelForm):
    """Where a commission is paid: a Skrill address only while the store has
    a Skrill account to pay it from, or the profile names one."""

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        if not services.skrill_api().configured and not self.instance.skrill_email:
            del self.fields["skrill_email"]


class ApplyForm(PaidByForm):
    accept_terms = forms.BooleanField(
        label="I accept the affiliate terms: I say that it is advertising wherever I put a link, I do not bid on a merchant's name in search "
              "advertising, and I am eighteen or older", required=True)

    class Meta:
        model = AffiliateProfile
        fields = ["handle", "phone", "website", "channels", "legal_name", "vat_id", "payout_details", "skrill_email"]
        widgets = {"channels": forms.Textarea(attrs={"rows": 3}), "payout_details": forms.Textarea(attrs={"rows": 3})}

    def clean_handle(self):
        handle = self.cleaned_data["handle"].strip()
        if AffiliateProfile.objects.filter(handle__iexact=handle).exists() or handle.lower().startswith("erased."):
            raise ValidationError("That name is taken.")
        return handle

    def clean_phone(self):
        phone = "".join(self.cleaned_data["phone"].split())
        digits = phone[1:] if phone.startswith("+") else phone
        if not phone.startswith("+") or not digits.isdigit() or not 7 <= len(digits) <= 15:
            raise ValidationError("With the country's code, digits only: +491701234567.")
        return phone


class ProfileEditForm(PaidByForm):
    class Meta:
        model = AffiliateProfile
        fields = ["website", "channels", "legal_name", "vat_id", "payout_details", "skrill_email"]
        widgets = {"channels": forms.Textarea(attrs={"rows": 3}), "payout_details": forms.Textarea(attrs={"rows": 3})}


LABEL = re.compile(r"[^A-Za-z0-9._-]+")   # a campaign's name in a link: what needs no escaping


def clean_label(text: str) -> str:
    """A campaign's name as a link carries it: letters, digits, dots,
    dashes and underscores, 32 at most; anything else becomes a dash."""
    return LABEL.sub("-", (text or "").strip()).strip("-")[:32]


def _link(request, profile: AffiliateProfile, app: App | None = None, label: str = "") -> str:
    label = clean_label(label)
    return f"{settings.BASE_URL}/r/{profile.handle}/" + (f"{app.app_id}/" if app else "") + (f"?s={quote(label)}" if label else "")


def _join_link(profile: AffiliateProfile) -> str:
    return f"{settings.BASE_URL}/affiliate/join/{profile.handle}/"


# A link's QR code: the same picture for a web page, a poster and the
# native store, from one address beside the link's own. Asking for the
# picture is not following the link: nothing is counted.

QR_SIZES = (120, 2000)   # a PNG's width in pixels, about: a module is a whole number of pixels, two at least
QR_COLOURS = {"#000000": "Black", "#0f172a": "Ink", "#1d4ed8": "Blue", "#0f766e": "Teal", "#7c3aed": "Violet", "#b91c1c": "Red", "#b45309": "Amber", "#166534": "Green"}


def qr_colour(value: str) -> str:
    """A colour for the code: one of the dark ones offered, else black. A
    light colour would not scan, so nothing else is taken."""
    value = (value or "").strip().lower()
    value = "#" + value if value and not value.startswith("#") else value
    return value if value in QR_COLOURS else "#000000"


def _qr_response(request, link: str, name: str, kind: str):
    if too_many(request, "affiliate-qr", 600, 3600):
        return HttpResponse("Too many pictures asked for; try again later.", status=429, content_type="text/plain")
    level = request.GET.get("level", "Q").upper()
    try:
        modules = qr.encode(link, level if level in qr.LEVELS else "Q")
    except qr.TooLong as error:   # a link is far too short for this
        raise Http404 from error
    # The colour of the code (`color`, #rrggbb, dark enough to scan) and a
    # caption under it (`caption`): the design's link maker has both.
    dark = qr_colour(request.GET.get("color", ""))
    caption = " ".join(request.GET.get("caption", "").split())[:qr.CAPTION_MOST]
    if kind == "svg":
        body, content_type = qr.svg(modules, title=link, dark=dark, caption=caption).encode("utf-8"), "image/svg+xml"
    else:
        try:
            wanted = int(request.GET.get("size", "600"))
        except ValueError:
            wanted = 600
        side = len(modules) + qr.QUIET_ZONE * 2
        body, content_type = qr.png(modules, scale=max(2, round(min(max(wanted, QR_SIZES[0]), QR_SIZES[1]) / side)), dark=dark, caption=caption), "image/png"
    response = HttpResponse(body, content_type=content_type)
    response["Cache-Control"] = "public, max-age=86400"
    response["X-Content-Type-Options"] = "nosniff"
    if request.GET.get("download"):
        response["Content-Disposition"] = f'attachment; filename="{name}.{kind}"'
    return response


@require_GET
@affiliates_on
def link_qr(request, handle: str, kind: str, app_id: str = ""):
    """/r/<handle>/qr.svg, /r/<handle>/<app>/qr.png: the QR code of an
    active affiliate's link, with its campaign (`?s=`). `level` is the
    error correction (L, M, Q, H; Q unless said), `size` a PNG's width in
    pixels, `download` makes it a file to save."""
    profile = AffiliateProfile.objects.filter(handle__iexact=handle, state=AffiliateProfile.ACTIVE).first()
    app = App.objects.public().filter(app_id=app_id).first() if app_id else None
    if profile is None or (app_id and app is None):
        raise Http404
    label = clean_label(request.GET.get("s", ""))
    name = "-".join(part for part in (profile.handle, app.app_id if app else "shop", label) if part)
    return _qr_response(request, _link(request, profile, app, label), name, kind)


@require_GET
@affiliates_on
def join_qr(request, handle: str, kind: str):
    """/affiliate/join/<handle>/qr.svg: the QR code of a recruiting link."""
    profile = AffiliateProfile.objects.filter(handle__iexact=handle, state=AffiliateProfile.ACTIVE).first()
    if profile is None:
        raise Http404
    return _qr_response(request, _join_link(profile), f"{profile.handle}-join", kind)


def _products(q: str = "", limit: int = 200) -> list[dict]:
    apps = App.objects.listed().exclude(pricing_model="free").select_related("publisher").order_by("name")
    if q:
        apps = apps.filter(Q(name__icontains=q) | Q(summary__icontains=q) | Q(publisher__name__icontains=q) | Q(category__iexact=q))
    rows = []
    for app in apps[:limit]:
        base, boost = services.percent_for(app)
        rows.append({"app": app, "base": base, "boost": boost, "total": format((base + boost).normalize(), "f")})
    rows.sort(key=lambda row: (-(row["base"] + row["boost"]), row["app"].name.lower()))
    return rows


@login_required
@affiliates_on
def home(request):
    profile = services.profile_of(request.user)
    if profile is None:
        form = ApplyForm(request.POST or None)
        if request.method == "POST" and form.is_valid():
            data = form.cleaned_data
            try:
                profile = services.apply(request.user, recruiter=request.session.pop(RECRUITER, ""),
                                         **{name: data[name] for name in form.fields if name in ApplyForm.Meta.fields})
            except services.AffiliateError as refused:
                form.add_error(None, str(refused))
            else:
                messages.success(request, "Your application is in. Prove your phone number below; the store then checks your identity.")
                return redirect("affiliate:home")
        return render(request, "form_page.html", {
            "form": form, "title": "Become an affiliate", "submit": "Apply",
            "lead": f"Advertise what the store sells and earn {format(settings.AFFILIATE_BASE_PERCENT.normalize(), 'f')} % of every sale your link "
                    "brings, and more where the publisher adds to it. Free, for you and for the publishers. An affiliate is a person the store "
                    "knows: you prove a phone number here, and the store checks an identity document before your links count."})
    recruits = []
    for recruit in profile.recruits.order_by("handle"):
        earned = Commission.objects.filter(affiliate=profile, basis=Commission.SUPER, share_of__affiliate=recruit).values("currency").annotate(sum=Sum("amount"))
        recruits.append({"handle": recruit.handle, "state": recruit.get_state_display(), "earned": _cents(earned, "sum")})
    since = timezone.now() - dt.timedelta(days=settings.AFFILIATE_LINK_DAYS)
    try:
        days = int(request.GET.get("days", "30"))
    except ValueError:
        days = 30
    return render(request, "affiliate/home.html", {
        "profile": profile, "sums": services.sums(profile), "numbers": stats.dashboard(profile, days),
        "lines": profile.commissions.select_related("order__app", "share_of__affiliate", "holdback", "payout")[:100],
        "payouts": profile.payouts.all()[:30], "minimum": settings.AFFILIATE_PAYOUT_MINIMUM, "leaving": services.leaving(profile),
        "holdback_percent": format(settings.AFFILIATE_HOLDBACK_PERCENT.normalize(), "f"), "holdback_months": settings.AFFILIATE_HOLDBACK_MONTHS,
        "clicks": Click.objects.filter(affiliate=profile, at__gte=since).count(),
        "by_app": (Click.objects.filter(affiliate=profile, at__gte=since).values("app__name", "app__app_id").annotate(clicks=Count("id")).order_by("-clicks")[:20]),
        "recruits": recruits, "general_link": _link(request, profile), "join_link": _join_link(profile),
        "products": _products(limit=12) if profile.active else [], "link_days": settings.AFFILIATE_LINK_DAYS,
        "approval_days": settings.AFFILIATE_APPROVAL_DAYS, "super_percent": format(settings.AFFILIATE_SUPER_PERCENT.normalize(), "f"),
        "sanctions": profile.sanctions.all(), "can_text": texts.can_send(), "edit_form": ProfileEditForm(instance=profile),
        "customers": Binding.objects.filter(affiliate=profile, state=Binding.ACTIVE).count(),
        "base_percent": format(settings.AFFILIATE_BASE_PERCENT.normalize(), "f")})


def _own_profile(request) -> AffiliateProfile:
    profile = services.profile_of(request.user)
    if profile is None:
        raise Http404
    return profile


@login_required
@require_POST
@affiliates_on
def phone(request):
    """Send the code to the profile's number, or take the code."""
    profile = _own_profile(request)
    if profile.phone_verified_at:
        return redirect("affiliate:home")
    if "code" in request.POST:
        if too_many(request, "affiliate-code", 10, 900, key=str(profile.pk)):
            messages.error(request, "Too many attempts. Wait fifteen minutes and try again.")
        elif services.confirm_phone(profile, request.POST.get("code", "")):
            messages.success(request, "Your phone number is proven.")
        else:
            messages.error(request, "That is not the code, or it is older than ten minutes. Ask for a new one.")
    elif too_many(request, "affiliate-text", 3, 3600, key=str(profile.pk)):
        messages.error(request, "Three texts an hour are enough. Try again later.")
    else:
        try:
            services.send_phone_code(profile)
            messages.success(request, f"A code is on its way to {profile.phone}.")
        except (services.AffiliateError, texts.TextError) as refused:
            messages.error(request, str(refused))
    return redirect("affiliate:home")


@login_required
@require_POST
@affiliates_on
def edit(request):
    profile = _own_profile(request)
    form = ProfileEditForm(request.POST, instance=profile)
    if form.is_valid():
        form.save()
        messages.success(request, "Saved.")
    else:
        messages.error(request, "Not saved: " + "; ".join(f"{name}: {', '.join(errors)}" for name, errors in form.errors.items()))
    return redirect("affiliate:home")


@login_required
@require_POST
@affiliates_on
def pause(request):
    """An affiliate's own pause, and its end: links earn nothing meanwhile."""
    profile = _own_profile(request)
    if profile.state == AffiliateProfile.ACTIVE:
        profile.state = AffiliateProfile.PAUSED
    elif profile.state == AffiliateProfile.PAUSED and profile.identified:
        profile.state = AffiliateProfile.ACTIVE
    profile.save(update_fields=["state"])
    return redirect("affiliate:home")


@login_required
@require_POST
@affiliates_on
def statement(request, pk: int):
    """What the affiliate says to a block or a ban: added to its record."""
    row = get_object_or_404(Sanction, pk=pk, affiliate=_own_profile(request))
    text = request.POST.get("statement", "").strip()
    if text:
        services.add_statement(row, text[:4000])
        messages.success(request, "Your statement is on the record; the store answers by mail.")
    return redirect("affiliate:home")


@login_required
@affiliates_on
def payout(request, pk: int):
    """A payout as the affiliate's statement: what it holds, and whether it
    was paid."""
    subject = get_object_or_404(AffiliatePayout, pk=pk, affiliate=_own_profile(request))
    return render(request, "affiliate/payout.html", {"payout": subject, **services.statement(subject)})


def _csv_response(subject: AffiliatePayout) -> HttpResponse:
    body = documents.statement_csv(subject, services.statement(subject))
    response = HttpResponse(body, content_type="text/csv; charset=utf-8")
    response["Content-Disposition"] = f'attachment; filename="affiliate-payout-{subject.pk}.csv"'
    return response


@login_required
@affiliates_on
def payout_csv(request, pk: int):
    """The statement as a file a spreadsheet opens."""
    return _csv_response(get_object_or_404(AffiliatePayout, pk=pk, affiliate=_own_profile(request)))


@login_required
@affiliates_on
def payout_document(request, pk: int):
    """The self-billed credit note of a payout, a page to print or save as
    PDF; a 404 while the payout has none."""
    subject = get_object_or_404(AffiliatePayout, pk=pk, affiliate=_own_profile(request))
    if not subject.document_no:
        raise Http404
    return render(request, "affiliate/document.html", {"payout": subject, **documents.document(subject), **services.statement(subject)})


@login_required
@affiliates_on
def links(request):
    """The link maker: where it leads - the shop, a product, or the
    application to become an affiliate - and the campaign it belongs to
    give the link and its QR code, to copy and to save."""
    profile = _own_profile(request)
    if not profile.active:
        return redirect("affiliate:home")
    target, label = request.GET.get("to", ""), clean_label(request.GET.get("s", ""))
    apps = App.objects.listed().exclude(pricing_model="free").select_related("publisher").order_by("name")
    app = apps.filter(app_id=target).first() if target not in ("", "join") else None
    if target == "join":
        link, qr_path, earns = _join_link(profile), f"/affiliate/join/{profile.handle}/qr", None
    else:
        link = _link(request, profile, app, label)
        qr_path, earns = f"/r/{profile.handle}/" + (f"{app.app_id}/" if app else "") + "qr", None
        if app is not None:
            base, boost = services.percent_for(app)
            earns = {"total": format((base + boost).normalize(), "f"), "base": format(base.normalize(), "f"),
                     "boost": format(boost.normalize(), "f") if boost else ""}
    colour, caption = qr_colour(request.GET.get("color", "")), " ".join(request.GET.get("caption", "").split())[:qr.CAPTION_MOST]
    wanted = {}
    if label and target != "join":
        wanted["s"] = label
    if colour != "#000000":
        wanted["color"] = colour[1:]
    if caption:
        wanted["caption"] = caption
    query = urlencode(wanted)
    return render(request, "affiliate/links.html", {
        "profile": profile, "apps": apps[:500], "app": app, "target": "join" if target == "join" else (app.app_id if app else ""), "label": label,
        "link": link, "earns": earns, "qr_svg": f"{qr_path}.svg" + (f"?{query}" if query else ""),
        "qr_png": f"{qr_path}.png?" + (f"{query}&" if query else ""), "link_days": settings.AFFILIATE_LINK_DAYS,
        "colour": colour, "colours": QR_COLOURS.items(), "caption": caption,
        "base_percent": format(settings.AFFILIATE_BASE_PERCENT.normalize(), "f"),
        "super_percent": format(settings.AFFILIATE_SUPER_PERCENT.normalize(), "f")})


@login_required
@affiliates_on
def products(request):
    """Every product an affiliate can advertise, with what it pays."""
    profile = _own_profile(request)
    q = request.GET.get("q", "").strip()
    return render(request, "affiliate/products.html", {"profile": profile, "q": q, "products": _products(q), "link_days": settings.AFFILIATE_LINK_DAYS})


# ------------------------------------------------- the publisher's boosts

class BoostForm(forms.Form):
    scope = forms.ChoiceField(choices=Boost.SCOPES)
    app = forms.ModelChoiceField(queryset=App.objects.none(), required=False)
    category = forms.ChoiceField(choices=[("", "---------")] + list(constants.CATEGORIES), required=False)
    percent = forms.DecimalField(max_digits=5, decimal_places=2, label="Boost, in percent of the net price",
                                 help_text=f"From {services.BOOST_MIN} to {services.BOOST_MAX}. Taken from your proceeds of a sale an affiliate's link brought.")
    renewals = forms.BooleanField(required=False, label="Also on a subscription's renewals")
    valid_from = forms.DateField(required=False, widget=forms.DateInput(attrs={"type": "date"}))
    valid_until = forms.DateField(required=False, widget=forms.DateInput(attrs={"type": "date"}))

    def __init__(self, *args, publisher, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["app"].queryset = App.objects.filter(publisher=publisher).exclude(pricing_model="free").order_by("name")


class ReportForm(forms.Form):
    handle = forms.CharField(max_length=32, label="The affiliate", help_text="The name their links carry.")
    what = forms.CharField(widget=forms.Textarea(attrs={"rows": 3}), label="What they did", max_length=4000,
                           help_text="Where, when, and with which of your products. The operator reads it; the affiliate is told what is on the record.")
    evidence = forms.CharField(widget=forms.Textarea(attrs={"rows": 2}), required=False, max_length=4000, label="Evidence",
                               help_text="Addresses, dates, what a screenshot shows.")

    def clean_handle(self):
        profile = AffiliateProfile.objects.filter(handle__iexact=self.cleaned_data["handle"].strip()).first()
        if profile is None:
            raise ValidationError("No affiliate of that name.")
        return profile


@publisher_required(roles=None)
@affiliates_on
def console_affiliates(request):
    """The publisher's side: nothing to switch on - every paid app is in
    the programme - the boosts its owner may add, and a report of an
    affiliate to the operator."""
    publisher = request.publisher
    owner = request.publisher_role == PublisherMember.OWNER
    form = BoostForm(request.POST if request.method == "POST" and "report" not in request.POST else None, publisher=publisher)
    report_form = ReportForm(request.POST if request.method == "POST" and "report" in request.POST else None, prefix="report")
    if request.method == "POST" and "report" in request.POST:
        if report_form.is_valid():
            data = report_form.cleaned_data
            try:
                services.report(publisher, request.user, data["handle"], what=data["what"], evidence=data["evidence"])
                messages.success(request, "The report is with the operator, who answers here and by mail.")
                return redirect("console:affiliates")
            except services.AffiliateError as refused:
                report_form.add_error(None, str(refused))
    elif request.method == "POST":
        if "delete" in request.POST:
            if owner:
                row = get_object_or_404(Boost, pk=request.POST["delete"], publisher=publisher)
                services.audit(request.user, "affiliate.boost_removed", "publisher", publisher.slug, percent=str(row.percent), scope=row.scope)
                row.delete()
                messages.success(request, "The boost is removed. Sales already made keep it.")
            return redirect("console:affiliates")
        if form.is_valid():
            data = form.cleaned_data
            try:
                services.save_boost(publisher, request.user, scope=data["scope"], percent=data["percent"], app=data["app"], category=data["category"],
                                    renewals=data["renewals"], valid_from=data["valid_from"], valid_until=data["valid_until"])
                messages.success(request, "The boost is saved, and counts for sales from now on.")
                return redirect("console:affiliates")
            except services.AffiliateError as refused:
                form.add_error(None, str(refused))
    today = timezone.localdate()
    apps = []
    for app in App.objects.filter(publisher=publisher).exclude(pricing_model="free").order_by("name"):
        base, boost = services.percent_for(app, today)
        apps.append({"app": app, "base": base, "boost": boost})
    sold = (Commission.objects.filter(order__app__publisher=publisher, basis=Commission.PRODUCT_LINK)
            .values("affiliate__handle", "currency").annotate(lines=Count("id", filter=Q(amount__gt=0)), boost=Sum("merchant_part"))
            .order_by("affiliate__handle", "currency"))
    return render(request, "console/affiliates.html", {
        "form": form, "owner": owner, "boosts": Boost.objects.filter(publisher=publisher).select_related("app"), "apps": apps,
        "sold": _cents(sold, "boost"), "base_percent": format(settings.AFFILIATE_BASE_PERCENT.normalize(), "f"), "today": today,
        "report_form": report_form, "reports": AffiliateReport.objects.filter(publisher=publisher).select_related("affiliate")[:50]})


# ------------------------------------------------------------ the operator's

class ReviewForm(forms.Form):
    id_name = forms.CharField(label="Name on the document", max_length=200)
    id_birth_date = forms.DateField(label="Date of birth", widget=forms.DateInput(attrs={"type": "date"}))
    id_document = forms.ChoiceField(label="Document", choices=AffiliateProfile.DOCUMENTS)
    id_country = forms.CharField(label="Issuing country", max_length=2, help_text="Two letters, such as DE.")
    id_expires = forms.DateField(label="Valid until", required=False, widget=forms.DateInput(attrs={"type": "date"}))
    phone_confirmed = forms.BooleanField(required=False, label="I confirmed the phone number myself (where no code was entered)")

    def clean_id_country(self):
        country = tax.clean_country(self.cleaned_data["id_country"])
        if not country:
            raise ValidationError("Two letters, such as DE.")
        return country


class SanctionForm(forms.Form):
    kind = forms.ChoiceField(choices=[(Sanction.BLOCK, "Block, for a time or until lifted"), (Sanction.BAN, "Ban, for good")])
    rule = forms.CharField(max_length=200, label="The rule", help_text="The clause of the affiliate terms.")
    facts = forms.CharField(widget=forms.Textarea(attrs={"rows": 3}), label="What happened", help_text="When, and with which merchant's products. The affiliate is told this.")
    evidence = forms.CharField(widget=forms.Textarea(attrs={"rows": 2}), required=False, help_text="What the decision rests on.")
    until = forms.DateField(required=False, label="A block's last day", widget=forms.DateInput(attrs={"type": "date"}))
    money = forms.CharField(widget=forms.Textarea(attrs={"rows": 2}), required=False, label="The money", help_text="Which commissions are taken back, and what is paid.")


@operator_required(to="reports.handle")
@affiliates_on
def operator_affiliates(request):
    state = request.GET.get("state", AffiliateProfile.APPLIED)
    found = AffiliateProfile.objects.select_related("user", "superaffiliate")
    if state in dict(AffiliateProfile.STATES):
        found = found.filter(state=state)
    if state == "flagged":
        found = AffiliateProfile.objects.select_related("user", "superaffiliate").filter(risk_score__gte=RISK_FLAG).order_by("-risk_score")
    owed = services.owed()
    rows = [{"profile": profile, "owed": owed.get(profile.pk, [])} for profile in found[:300]]
    if request.method == "POST" and request.POST.get("action") == "close_report":
        row = get_object_or_404(AffiliateReport, pk=request.POST.get("report", ""))
        try:
            services.close_report(row, request.user, request.POST.get("outcome", ""))
            messages.success(request, "The report is closed; the merchant sees the outcome.")
        except services.AffiliateError as refused:
            messages.error(request, str(refused))
        return redirect("operator:affiliates")
    return render(request, "operator/affiliates.html", {
        "rows": rows, "state": state, "states": AffiliateProfile.STATES, "cost": services.cost(),
        "open_payouts": AffiliatePayout.objects.filter(state=AffiliatePayout.OPEN).count(), "can_text": texts.can_send(),
        "reports": AffiliateReport.objects.filter(state=AffiliateReport.OPEN).select_related("publisher", "affiliate", "reported_by"),
        "flagged": AffiliateProfile.objects.filter(risk_score__gte=RISK_FLAG).count(), "risk_flag": RISK_FLAG})


@operator_required(to="money.manage")
@affiliates_on
def operator_payouts(request):
    """The affiliates' payouts: make them for everything due, and see what
    is to pay."""
    until = services.default_until()
    if request.method == "POST":
        try:
            until = dt.date.fromisoformat(request.POST.get("until", ""))
            made = services.build(until, request.user)
            messages.success(request, f"{len(made)} payout(s) made for what was due on {until}." if made else f"Nothing was due on {until}.")
            return redirect("operator:affiliate_payouts")
        except (ValueError, services.AffiliateError) as refused:
            messages.error(request, str(refused) if isinstance(refused, services.AffiliateError) else "Give the day as YYYY-MM-DD.")
    state = request.GET.get("state", AffiliatePayout.OPEN)
    found = AffiliatePayout.objects.select_related("affiliate")
    if state in dict(AffiliatePayout.STATES):
        found = found.filter(state=state)
    page = Paginator(found, 50).get_page(request.GET.get("page"))
    return render(request, "operator/affiliate_payouts.html", {
        "page": page, "state": state, "states": AffiliatePayout.STATES, "until": until, "minimum": settings.AFFILIATE_PAYOUT_MINIMUM,
        "approval_days": settings.AFFILIATE_APPROVAL_DAYS})


@operator_required(to="money.manage")
@affiliates_on
def operator_payout(request, pk: int):
    """One payout: what it holds, where it goes, and marking it paid."""
    subject = get_object_or_404(AffiliatePayout.objects.select_related("affiliate__user", "created_by", "paid_by"), pk=pk)
    if request.GET.get("format") == "csv":
        return _csv_response(subject)
    if request.method == "POST":
        try:
            if request.POST.get("action") == "skrill":
                services.pay_through_skrill(subject, request.user)
                messages.success(request, f"Skrill paid {subject.gross} {subject.currency} to {subject.skrill_email}; the payout is marked paid.")
            else:
                services.mark_paid(subject, request.user, request.POST.get("reference", ""), request.POST.get("note", ""))
                messages.success(request, "The payout is marked paid.")
            return redirect("operator:affiliate_payout", pk)
        except services.AffiliateError as refused:
            messages.error(request, str(refused))
    return render(request, "operator/affiliate_payout.html", {
        "payout": subject, "skrill": services.can_pay_through_skrill(subject),
        "document": documents.document(subject) if subject.document_no else None, **services.statement(subject)})


@operator_required(to="programmes.manage")
@affiliates_on
def operator_affiliate(request, pk: int):
    profile = get_object_or_404(AffiliateProfile.objects.select_related("user", "superaffiliate"), pk=pk)
    review, sanction_form = ReviewForm(prefix="review"), SanctionForm(prefix="sanction")
    if request.method == "POST":
        action = request.POST.get("action", "")
        try:
            if action == "activate":
                review = ReviewForm(request.POST, prefix="review")
                if review.is_valid():
                    services.activate(profile, request.user, **review.cleaned_data)
                    messages.success(request, f"{profile.handle} is an affiliate.")
                    return redirect("operator:affiliate", pk)
            elif action == "sanction":
                sanction_form = SanctionForm(request.POST, prefix="sanction")
                if sanction_form.is_valid():
                    data = sanction_form.cleaned_data
                    services.sanction(profile, request.user, data["kind"], rule=data["rule"], facts=data["facts"], evidence=data["evidence"],
                                      until=data["until"], money=data["money"])
                    messages.success(request, "Done, and on the record. Tell the affiliate the rule and what happened: the page shows them both.")
                    return redirect("operator:affiliate", pk)
            elif action == "lift":
                services.lift(profile, request.user, request.POST.get("note", ""))
                messages.success(request, "The block is lifted.")
                return redirect("operator:affiliate", pk)
            elif action == "super":
                text = request.POST.get("super_percent", "").strip()
                profile.super_percent = None if not text else forms.DecimalField(max_digits=5, decimal_places=2, min_value=0, max_value=50).clean(text)
                profile.save(update_fields=["super_percent"])
                services.audit(request.user, "affiliate.super_percent", "affiliate", profile.handle, percent=text or "default")
                messages.success(request, "The superaffiliate's share is set.")
                return redirect("operator:affiliate", pk)
            elif action == "payout":
                made = services.build(timezone.localdate(), request.user, profile)
                messages.success(request, f"{len(made)} payout(s) made: pay each and mark it paid." if made
                                 else f"Nothing to pay: a balance under {settings.AFFILIATE_PAYOUT_MINIMUM} is carried.")
                return redirect("operator:affiliate", pk)
            elif action == "settle":
                done = services.settle_ban(profile, request.user, keep_approved=request.POST.get("approved", "pay") == "pay")
                messages.success(request, "Settled, and on the record: " + done["text"])
                return redirect("operator:affiliate", pk)
        except (services.AffiliateError, ValidationError) as refused:
            messages.error(request, refused.messages[0] if isinstance(refused, ValidationError) else str(refused))
        profile.refresh_from_db()
    return render(request, "operator/affiliate.html", {
        "profile": profile, "review": review, "sanction_form": sanction_form, "sums": services.sums(profile),
        "lines": profile.commissions.select_related("order__app", "share_of__affiliate", "holdback", "payout")[:100],
        "payouts": profile.payouts.all()[:30], "minimum": settings.AFFILIATE_PAYOUT_MINIMUM, "leaving": services.leaving(profile),
        "sanctions": profile.sanctions.select_related("decided_by"), "recruits": profile.recruits.order_by("handle"),
        "default_super": format(settings.AFFILIATE_SUPER_PERCENT.normalize(), "f"), "can_text": texts.can_send(),
        "customers": Binding.objects.filter(affiliate=profile, state=Binding.ACTIVE).count(),
        "ban": profile.sanctions.filter(kind=Sanction.BAN).first() if profile.state == AffiliateProfile.BANNED else None,
        "reports": profile.reports.select_related("publisher", "reported_by"), "risk_flag": RISK_FLAG,
        "risk_notes": [line for line in profile.risk_notes.split("\n") if line]})
