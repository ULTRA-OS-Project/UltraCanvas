"""UltraAffiliates as a JSON service, for the native store and for the
UltraAffiliates application.

The native store:

    POST /v1/affiliates/click   {handle, app?, s?}  ->  {token, handle, app, days}

The native store registers `ultrastore://r/<handle>[/<app>][?s=<campaign>]`
beside its `ultrastore://code/` links. Following one is a click on the
affiliate's link, as a browser's `/r/<handle>/<app>/` would be, recorded
here on the store's behalf; the token comes back and the store keeps it
for `days` (the days a link counts), to send as `ref` with the checkout of
that app and as `via` with any checkout, exactly as the web buy page does
(Apps/UltraStore/core/Purchase.cpp). An unknown affiliate or app is a 404,
and nothing is recorded.

The UltraAffiliates application (Apps/UltraAffiliates/core/
AffiliateClient.cpp) has what the pages under /affiliate/ have. Anyone:

    GET  /v1/affiliates/programme   the programme's terms in numbers: the percentages, the days, the
                                    minimum, whether a text and Skrill are possible, a QR code's colours

A signed-in person - `Authorization: Bearer <access token>` of a sign-in at
the account that was granted the scope `affiliate`:

    GET  /v1/affiliates/me                      {name, email, profile}: null before they applied; the profile's `payouts_from` is the
                                                day payouts are made again after the payout details changed, or empty; `identity_url` is where
                                                UltraVerify checks who they are, empty when it has or is switched off, and `identity_by` the day
                                                until when one who was there before is asked to have it done
    POST /v1/affiliates/me                      {handle, phone, website?, channels?, legal_name?, vat_id?, payout_details?,
                                                skrill_email?, recruiter?, accept_terms} -> as GET: the application
    PUT  /v1/affiliates/me                      {website?, channels?, legal_name?, vat_id?, payout_details?, skrill_email?}
    POST /v1/affiliates/me/phone                a code by text to the profile's number -> {sent, phone}
    POST /v1/affiliates/me/phone/confirm        {code} -> as GET me
    POST /v1/affiliates/me/pause, .../resume    -> as GET me
    POST /v1/affiliates/me/sanctions/<id>/statement   {statement} -> as GET me
    GET  /v1/affiliates/me/numbers[?days=7|30|90|365]
    GET  /v1/affiliates/me/commissions[?offset=&limit=]   -> {items, total}
    GET  /v1/affiliates/me/products[?q=]        what can be advertised, what it pays, and the person's link to it
    GET  /v1/affiliates/me/payouts              -> {items}
    GET  /v1/affiliates/me/payouts/<id>         with its statement, line by line; .../csv the statement as a file

A link's QR code is the picture beside the link (web/affiliates.py). Money
is a text with two places, a percentage a text, a day "YYYY-MM-DD". Errors
are {"error", "error_description"}; a form that is not right (400,
`invalid`) names each field as well: {"fields": {name: {code, message}}}.
While the programme is switched off, every call is a 404.
"""

from __future__ import annotations

import datetime as dt
import json
from decimal import ROUND_HALF_UP, Decimal
from functools import wraps
from urllib.parse import urlsplit

from django.conf import settings
from django.db.models import Count, Sum
from django.http import HttpResponse, JsonResponse
from django.utils import timezone
from django.views.decorators.csrf import csrf_exempt
from django.views.decorators.http import require_POST

from .. import qr, texts
from ..affiliates import documents, links, services, stats, verification
from ..affiliates.forms import TERMS, ApplyForm, ProfileEditForm
from ..affiliates.models import AffiliatePayout, AffiliateProfile, Binding, Click, Commission, Sanction
from ..accounts import shield
from ..identity import hosts, provider
from ..web.utils import client_address, too_many
from .feedback import Refused, bearer, body_of, page, person, route, text
from .views import answer, error

SCOPE = "affiliate"
CENT = Decimal("0.01")


@csrf_exempt
@require_POST
def click(request):
    if not services.enabled():
        return error(404, "not_found", "The affiliate programme is not switched on")
    if too_many(request, "affiliate-click-api", 60, 3600):
        return error(429, "too_many_requests", "Too many links from this address; try again later")
    try:
        body = json.loads(request.body or b"{}")
    except ValueError:
        body = None
    handle = str(body.get("handle") or "").strip() if isinstance(body, dict) else ""
    if not handle:
        return error(400, "bad_request", "The body is a JSON object naming the affiliate (handle), and the app if the link is to one")
    app_id = str(body.get("app") or "").strip()
    recorded = services.click_from_client(handle, app_id, str(body.get("s") or ""))
    if recorded is None:
        return error(404, "not_found", "No active affiliate of that name, or no such app")
    return answer({"token": recorded.token, "handle": recorded.affiliate.handle, "app": recorded.app.app_id if recorded.app_id else "",
                   "days": settings.AFFILIATE_LINK_DAYS})


# ----- who is asking -----

def programme_route(**handlers):
    """An address of the programme: a 404 while it is switched off, and a
    sign-in without the scope told what it lacks (RFC 6750)."""
    def on(handler):
        @wraps(handler)
        def inner(request, **kwargs):
            if not services.enabled():
                raise Refused(404, "not_found", "The affiliate programme is not switched on")
            return handler(request, **kwargs)
        return inner
    answered = route(**{method: on(handler) for method, handler in handlers.items()})

    @csrf_exempt
    def view(request, **kwargs):
        response = answered(request, **kwargs)
        if getattr(request, "affiliate_scope_missing", False):
            response["WWW-Authenticate"] = f'Bearer error="insufficient_scope", scope="{SCOPE}"'
        return response
    return view


def affiliate_person(request):
    """The signed-in account, whose sign-in was granted the affiliate's
    side of it: what a person earns, and where it is paid, is not every
    application's to read."""
    user = person(request)
    if provider.person_with_scope(bearer(request), SCOPE) is None:
        request.affiliate_scope_missing = True
        raise Refused(403, "insufficient_scope", f"This sign-in was not granted the affiliate profile (scope {SCOPE}): sign in again")
    return user


def own_profile(request) -> AffiliateProfile:
    profile = services.profile_of(affiliate_person(request))
    if profile is None:
        raise Refused(404, "no_profile", "This account is no affiliate yet")
    return profile


# ----- as the answers carry it -----

def money(value) -> str:
    """Two places, always: SQLite hands a sum back as a float with its tail."""
    return str(Decimal(str(value or 0)).quantize(CENT, rounding=ROUND_HALF_UP))


def percent(value) -> str:
    return format(Decimal(value).normalize(), "f")


def day(value) -> str:
    if value is None:
        return ""
    if isinstance(value, dt.datetime):
        value = timezone.localtime(value).date()
    return value.isoformat()


def sum_out(row: dict) -> dict:
    return {"currency": row["currency"], "pending": money(row["pending"]), "held": money(row["held"]), "next_release": day(row["next_release"]),
            "next_release_amount": money(row["next_release_amount"]), "balance": money(row["balance"]), "to_pay": money(row["to_pay"]),
            "paid": money(row["paid"]), "vat_paid": money(row.get("vat_paid")), "payable": bool(row["payable"])}


def sanction_out(row: Sanction) -> dict:
    # Not the evidence: it may name somebody else, and is given on request.
    return {"id": row.pk, "kind": row.kind, "rule": row.rule, "facts": row.facts, "until": day(row.until), "at": day(row.at), "money": row.money,
            "statement": row.statement}


def line_out(line: Commission) -> dict:
    """A commission: what was bought and when, never who bought - of a
    bound customer the number the affiliate knows them by."""
    held = getattr(line, "holdback", None) if line.state == Commission.APPROVED else None
    return {"id": line.pk, "date": day(line.created), "product": line.order.app_name, "basis": line.basis, "state": line.state,
            "customer": line.binding_id or 0,
            "affiliate": line.share_of.affiliate.handle if line.basis == Commission.SUPER and line.share_of_id else "",
            "label": line.label, "net": money(line.net), "percent": line.percent_text, "amount": money(line.amount), "currency": line.currency,
            "approve_after": day(line.approve_after) if line.state == Commission.PENDING else "", "awaits_delivery": line.awaits_delivery,
            "held": money(line.held), "held_until": day(held.release_on) if held else "", "released": bool(held and held.released_on),
            "from_holdback": money(line.from_holdback), "payable": money(line.payable),
            "payout": line.payout_id or 0, "paid": bool(line.payout_id and line.payout.state == AffiliatePayout.PAID)}


def payout_out(payout: AffiliatePayout) -> dict:
    return {"id": payout.pk, "currency": payout.currency, "amount": money(payout.amount), "gross": money(payout.gross), "until": day(payout.until),
            "state": payout.state, "created": day(payout.created), "paid_on": day(payout.paid_at), "reference": payout.reference,
            "regardless": payout.regardless, "details": payout.details, "skrill_email": payout.skrill_email,
            "document_no": payout.document_no, "document_issued": day(payout.document_issued), "vat": money(payout.document_vat),
            "vat_percent": payout.vat_percent_text,
            # A page in the browser, to print or keep as PDF; the browser signs in as it does everywhere.
            "document_url": f"{settings.BASE_URL}/affiliate/payouts/{payout.pk}/document/" if payout.document_no else ""}


def profile_out(profile: AffiliateProfile) -> dict:
    since = timezone.now() - dt.timedelta(days=settings.AFFILIATE_LINK_DAYS)
    clicks = Click.objects.filter(affiliate=profile, at__gte=since)
    shares: dict[int, list[dict]] = {}
    for row in (Commission.objects.filter(affiliate=profile, basis=Commission.SUPER).values("share_of__affiliate", "currency")
                .annotate(sum=Sum("amount")).order_by("currency")):
        shares.setdefault(row["share_of__affiliate"], []).append({"currency": row["currency"], "amount": money(row["sum"])})
    return {
        "handle": profile.handle, "state": profile.state, "website": profile.website, "channels": profile.channels,
        "legal_name": profile.legal_name, "vat_id": profile.vat_id, "payout_details": profile.payout_details, "skrill_email": profile.skrill_email,
        "phone": profile.phone, "phone_verified": verification.phone_proven(profile), "identity_checked": profile.id_checked_at is not None or verification.identified(profile),
        # with UltraVerify: where they have it checked, and until when one who was there before is asked to be met
        "identity_url": hosts.verify_url("home") if verification.enabled() and not verification.identified(profile) else "", "identity_by": day(verification.asked_by(profile)),
        "created": day(profile.created), "active_since": day(profile.activated_at), "leaving": services.leaving(profile),
        "payouts_from": day(profile.payouts_from),
        "superaffiliate": profile.superaffiliate.handle if profile.superaffiliate_id else "",
        "shop_link": links.link(profile), "join_link": links.join_link(profile), "clicks": clicks.count(),
        "clicks_by_product": [{"app": row["app__app_id"] or "", "product": row["app__name"] or "", "clicks": row["n"]}
                              for row in clicks.values("app__app_id", "app__name").annotate(n=Count("id")).order_by("-n", "app__name")[:20]],
        "customers": Binding.objects.filter(affiliate=profile, state=Binding.ACTIVE).count(),
        "sums": [sum_out(row) for row in services.sums(profile)],
        "recruits": [{"handle": recruit.handle, "state": recruit.state, "earned": shares.get(recruit.pk, [])}
                     for recruit in profile.recruits.order_by("handle")],
        "sanctions": [sanction_out(row) for row in profile.sanctions.all()]}


def me_out(user, profile: AffiliateProfile | None) -> dict:
    return {"name": user.name, "email": user.email, "profile": profile_out(profile) if profile is not None else None}


def refused_json(status: int, code: str, description: str, **more) -> JsonResponse:
    """A refusal that keeps what was written on the way to it - a try at a
    code counts - where raising Refused would take it back."""
    response = JsonResponse({"error": code, "error_description": description, **more}, status=status, json_dumps_params={"ensure_ascii": False})
    response["Cache-Control"] = "no-store"
    return response


def not_right(fields: dict[str, dict]) -> JsonResponse:
    return refused_json(400, "invalid", "; ".join(f"{name}: {row['message']}" for name, row in fields.items()), fields=fields)


def form_errors(form) -> dict[str, dict]:
    out = {}
    for name, errors in form.errors.as_data().items():
        first = errors[0]
        out[name] = {"code": first.code or "invalid", "message": first.messages[0]}
    return out


# ----- anyone -----

def programme(request) -> dict:
    own = links.own_rates()
    return {"base_percent": percent(settings.AFFILIATE_BASE_PERCENT), "own_software_percent": own.get("software", ""),
            "own_hardware_percent": own.get("hardware", ""), "super_percent": percent(settings.AFFILIATE_SUPER_PERCENT),
            "link_days": settings.AFFILIATE_LINK_DAYS, "approval_days": settings.AFFILIATE_APPROVAL_DAYS,
            "holdback_percent": percent(settings.AFFILIATE_HOLDBACK_PERCENT), "holdback_months": settings.AFFILIATE_HOLDBACK_MONTHS,
            "payout_minimum": money(settings.AFFILIATE_PAYOUT_MINIMUM), "can_text": texts.can_send(), "skrill": services.skrill_api().configured,
            "terms": TERMS, "periods": list(stats.PERIODS), "qr_colours": list(links.QR_COLOURS), "caption_most": qr.CAPTION_MOST}


# ----- the person -----

def me(request) -> dict:
    user = affiliate_person(request)
    return me_out(user, services.profile_of(user))


def recruiter_of(value: str) -> str:
    """The handle in what was given as "who told me about it": the name, or
    the recruiting link itself."""
    value = value.strip()
    if "://" in value:
        parts = [part for part in urlsplit(value).path.split("/") if part]
        value = parts[parts.index("join") + 1] if "join" in parts[:-1] else ""
    return value


def apply(request):
    user = affiliate_person(request)
    if services.profile_of(user) is not None:
        raise Refused(409, "exists", "This account has an affiliate profile already")
    if too_many(request, "affiliate-apply", 20, 3600, key=str(user.pk)):
        raise Refused(429, "too_many_requests", "Too many tries; try again later")
    body = body_of(request)
    form = ApplyForm({name: body[name] for name in [*ApplyForm.Meta.fields, "accept_terms"] if name in body})
    fields = {} if form.is_valid() else form_errors(form)
    named = text(body, "recruiter", 300)
    recruiter = recruiter_of(named)
    if named.strip() and not AffiliateProfile.objects.filter(handle__iexact=recruiter, state=AffiliateProfile.ACTIVE).exists():
        # A browser that followed the link of somebody who has left goes on without them; a name typed here is worth a word.
        fields["recruiter"] = {"code": "unknown", "message": "No active affiliate of that name."}
    if fields:
        return not_right(fields)
    try:
        profile = services.apply(user, recruiter=recruiter, **form.profile_fields())
    except services.AffiliateError as refused:
        raise Refused(409, "refused", str(refused)) from refused
    return me_out(user, profile)


def edit(request):
    profile = own_profile(request)
    body = body_of(request)
    # What is not sent stays as it is.
    form = ProfileEditForm({name: body.get(name, getattr(profile, name)) for name in ProfileEditForm.Meta.fields}, instance=profile)
    if not form.is_valid():
        return not_right(form_errors(form))
    return me_out(profile.user, form.save())


def send_code(request):
    profile = own_profile(request)
    if verification.phone_proven(profile):
        raise Refused(409, "proven", "The phone number is proven already")
    if too_many(request, "affiliate-text", 3, 3600, key=str(profile.pk)):
        raise Refused(429, "too_many_requests", "Three texts an hour are enough. Try again later.")
    try:
        services.send_phone_code(profile)
    except services.TooManyTexts as refused:
        raise Refused(429, "too_many_requests", str(refused)) from refused
    except (services.AffiliateError, texts.TextError) as refused:
        raise Refused(503, "not_sent", str(refused)) from refused
    return {"sent": True, "phone": profile.phone}


def confirm_code(request):
    profile = own_profile(request)
    code = text(body_of(request), "code", 16, 1)
    if not verification.phone_proven(profile):
        if shield.tries("affiliate-code", str(profile.pk), client_address(request), 10, 900):      # a guess: by the network
            raise Refused(429, "too_many_requests", "Too many attempts. Wait fifteen minutes and try again.")
        if not services.confirm_phone(profile, code):
            # Answered, not raised: raising would take back the count of the tries.
            return refused_json(400, "wrong_code", "That is not the code, or it is older than ten minutes. Ask for a new one.")
    return me_out(profile.user, profile)


def pause(request) -> dict:
    profile = own_profile(request)
    if profile.state == AffiliateProfile.ACTIVE:
        profile.state = AffiliateProfile.PAUSED
        profile.save(update_fields=["state"])
    elif profile.state != AffiliateProfile.PAUSED:
        raise Refused(409, "not_active", "Only an active profile can be paused")
    return me_out(profile.user, profile)


def resume(request) -> dict:
    profile = own_profile(request)
    if profile.state == AffiliateProfile.PAUSED and profile.identified:
        profile.state = AffiliateProfile.ACTIVE
        profile.save(update_fields=["state"])
    elif profile.state != AffiliateProfile.ACTIVE:
        raise Refused(409, "not_paused", "Only a paused profile can be taken up again")
    return me_out(profile.user, profile)


def statement(request, pk: int) -> dict:
    """What the affiliate says to a block or a ban: added to its record."""
    profile = own_profile(request)
    row = profile.sanctions.filter(pk=pk).first()
    if row is None:
        raise Refused(404, "not_found", "There is no such record")
    said = text(body_of(request), "statement", 4000).strip()
    if not said:
        raise Refused(400, "bad_request", "statement is missing")
    services.add_statement(row, said)
    return me_out(profile.user, profile)


def numbers(request) -> dict:
    profile = own_profile(request)
    asked = request.GET.get("days", "30")
    found = stats.dashboard(profile, int(asked) if asked.isdigit() and len(asked) < 5 else 30)
    def earned(rows: list[dict]) -> list[dict]:
        return [{"currency": row["currency"], "amount": money(row["amount"])} for row in rows]
    return {
        "days": found["days"], "since": day(found["since"]), "clicks": found["clicks"], "sales": found["sales"], "customers": found["customers"],
        "earned": earned(found["earned"]),
        "campaigns": [{"label": row["label"], "clicks": row["clicks"], "sales": row["sales"], "earned": earned(row["earned"])} for row in found["campaigns"]],
        "products": [{"product": row["product"], "sales": row["sales"], "earned": earned(row["earned"])} for row in found["products"]],
        "chart": [{"currency": series["currency"],
                   "weeks": [{"from": day(week["from"]), "links": money(week["links"]), "customers": money(week["customers"]),
                              "share": money(week["share"]), "total": money(week["total"])} for week in series["weeks"]]}
                  for series in found["chart"]]}


def commissions(request) -> dict:
    lines = own_profile(request).commissions.select_related("order__app", "order__delivery", "payment", "share_of__affiliate", "holdback", "payout")
    offset, limit = page(request)
    return {"items": [line_out(line) for line in lines[offset:offset + limit]], "total": lines.count()}


def products(request) -> dict:
    profile = own_profile(request)
    items = []
    for row in links.products(request.GET.get("q", "").strip()[:80]):
        app = row["app"]
        items.append({
            "app": app.app_id, "name": app.name, "summary": app.summary, "publisher": app.publisher.name, "category": app.category_name,
            "price": money(app.price), "currency": app.currency, "pricing": app.pricing_model, "page": settings.BASE_URL + app.get_absolute_url(),
            "base": percent(row["base"]), "boost": percent(row["boost"]), "total": row["total"], "link": links.link(profile, app)})
    return {"items": items}


def payouts(request) -> dict:
    return {"items": [payout_out(payout) for payout in own_profile(request).payouts.all()[:200]]}


def own_payout(request, pk: int) -> AffiliatePayout:
    payout = own_profile(request).payouts.filter(pk=pk).first()
    if payout is None:
        raise Refused(404, "not_found", "There is no such payout")
    return payout


def payout(request, pk: int) -> dict:
    subject = own_payout(request, pk)
    rows = services.statement(subject)
    return {**payout_out(subject),
            "lines": [line_out(line) for line in [*rows["earned"], *rows["back"]]],
            "releases": [{"date": day(held.released_on), "product": held.commission.order.app_name, "sold_on": day(held.commission.payment.at),
                          "amount": money(held.left)} for held in rows["releases"]],
            "commissions": money(rows["commissions"]), "held": money(rows["held"]), "taken_back": money(rows["taken_back"]),
            "released": money(rows["released"])}


def payout_csv(request, pk: int) -> HttpResponse:
    subject = own_payout(request, pk)
    response = HttpResponse(documents.statement_csv(subject, services.statement(subject)), content_type="text/csv; charset=utf-8")
    response["Content-Disposition"] = f'attachment; filename="affiliate-payout-{subject.pk}.csv"'
    response["Cache-Control"] = "no-store"
    return response
