"""The programmes on the desk: the affiliates with what merchants report of
them, and advertising - the ads that wait for a look, the campaigns, the
places an ad may appear in, the policy and the settings. What the operator's
pages do (web/affiliates.py, web/direct_ads.py, web/promote.py), through the
same functions."""

from __future__ import annotations

import datetime as dt
from decimal import Decimal

from django.conf import settings
from django.db import transaction
from django.db.models import Q
from django.utils import timezone

from .. import texts
from ..affiliates import services as affiliates
from ..affiliates import verification
from ..affiliates.models import RISK_FLAG, AffiliateProfile, AffiliateReport, Binding, Commission, Sanction
from ..billing import paid_to, tax
from ..promote import direct, listing_ads
from ..promote import services as promote
from ..promote.models import AREAS, Balance, Campaign, DirectAd, LedgerEntry, Placement, PolicyAcceptance, PolicyVersion
from ..promote.policy_text import PREPARED
from ..store.models import Publisher
from ..verify import services as verify
from .sheets import AMOUNT, CHOICE, DAY, LINE, LINES, TICK, Act, Asked, Field, Kind, Label, Listing, Refused, Row, Sheet, badge, facts, kind, link, money, notes, opens, percent, pictures, several, table, words
from .store import address, past

MANAGE = "programmes.manage"
TWICE = dt.timedelta(minutes=10)        # the same voucher again within this is the first one, asked for twice
TONES = {"applied": "wait", "active": "good", "paused": "", "blocked": "bad", "banned": "bad", "closed": "", "open": "wait", "waiting": "wait", "confirmed": "good", "change": "info", "refused": "bad", "ended": "", "planned": ""}


def state_of(name: str, state: str) -> dict:
    return badge(Label(name), TONES.get(state, ""))


def number_of(pk: str) -> int | None:
    return int(pk) if pk.isdecimal() and len(pk) < 19 else None


# --------------------------------------------------------- the affiliates

@kind
class AffiliateKind(Kind):
    kind, area, name = "affiliate", "programmes", Label("Affiliates")
    searches = True
    filters = (("applied", Label("Applied")), ("active", Label("Active")), ("flagged", Label("Flagged")), ("not_met", Label("Not met yet")), ("paused", Label("Paused")), ("blocked", Label("Blocked")),
               ("banned", Label("Banned")), ("closed", Label("Closed")), ("", Label("Everybody")))

    def on(self):
        return settings.AFFILIATES

    def listing(self, user, state, words_, offset, limit):
        found = AffiliateProfile.objects.select_related("user").order_by("-created", "-pk")
        if state == "flagged":
            found = found.filter(risk_score__gte=RISK_FLAG).order_by("-risk_score", "pk")
        elif state == "not_met":
            found = found.filter(pk__in=[p.pk for p in verification.not_met()])
        elif state:
            found = found.filter(state=state)
        if state == AffiliateProfile.APPLIED:
            found = found.order_by("created", "pk")
        if words_:
            found = found.filter(Q(handle__icontains=words_) | Q(user__email__iexact=words_))
        rows, owed = list(found[offset:offset + limit]), affiliates.owed()
        blocks = []
        if not texts.can_send():
            blocks.append(notes("", [Label("The store sends no text messages: confirm an applicant's phone number yourself.")], "wait"))
        if state == "flagged":
            blocks.append(notes("", [Label("The daily run gave them points for patterns in their clicks and sales. Points decide nothing: open one and read what was seen.")]))
        if state == "not_met" and verification.enabled():
            blocks.append(notes("", [Label("Their identity was checked from a document. They were asked to be met in a video call. Nothing of theirs stops when they are not."), verification.due()]))
        cost = affiliates.cost()
        if cost and not state:
            blocks.append(table(Label("Commissions so far"), [Label("In total"), Label("From the store's fee"), Label("From the publishers' boosts")],
                                [[money(row[name], row["currency"]) for name in ("total", "operator", "merchants")] for row in cost]))
        return Listing([Row(str(p.pk), p.handle, [p.user.email, p.created, *(money(s["sum"], s["currency"]) for s in owed.get(p.pk, []))], self.badges(p)) for p in rows], found.count(), blocks)

    @staticmethod
    def badges(p: AffiliateProfile) -> list[dict]:
        return [state_of(p.get_state_display(), p.state)] + [badge(Label("Flagged"), "bad")] * p.flagged

    def find(self, pk):
        return AffiliateProfile.objects.select_related("user", "superaffiliate", "id_checked_by").filter(pk=number_of(pk)).first()

    @staticmethod
    def identity(p: AffiliateProfile) -> list[dict]:
        if verification.enabled():
            proof, payee = verify.checked(p.user_id), verification.payee(p)
            lines = [facts(Label("Identity"), (Label("Identity check"), Label(verify.HOW_CHECKED[proof.method]) if proof else Label("Not checked")), (Label("Checked on"), proof.at if proof else None),
                           (Label("To be met in a video call by"), verification.asked_by(p)),
                           (Label("The name the money goes to"), Label("It is the one that was checked.") if payee else Label("Nobody can say yet whether it is theirs.") if payee is None else
                            Label("It is not the one that was checked. A company's may be right.")))]
            missing = verification.missing(p) if p.state == AffiliateProfile.APPLIED else ""
            return lines + ([notes(Label("Still missing"), [missing], "wait")] if missing else [])
        if not p.id_checked_at:
            return [facts(Label("Identity"), (Label("Identity check"), Label("Not checked")))]
        return [facts(Label("Identity"), (Label("Name on the document"), p.id_name), (Label("Date of birth"), p.id_birth_date), (Label("Document"), Label(p.get_id_document_display())), (Label("Issuing country"), p.id_country),
                      (Label("Valid until"), p.id_expires), (Label("Checked on"), p.id_checked_at), (Label("Checked by"), p.id_checked_by.display_name if p.id_checked_by else ""))]

    @staticmethod
    def why(line: Commission):
        if line.basis == "super":
            return Label("An affiliate they brought in")
        return Label("A customer of theirs") if line.basis == "bound_customer" else Label("Their link")

    @staticmethod
    def standing(line: Commission):
        if line.payout_id:
            return opens("affiliate_payout", line.payout_id, f"#{line.payout_id}")
        return Label("Waiting for the delivery") if line.awaits_delivery else Label(line.get_state_display())

    def sheet(self, user, p):
        proven = p.phone_verified_at or verification.enabled() and verification.phone_proven(p)
        share = p.super_percent if p.super_percent is not None else settings.AFFILIATE_SUPER_PERCENT
        lines = list(p.commissions.select_related("order__app", "order__delivery", "payment", "share_of__affiliate", "holdback", "payout")[:100])
        sums, payouts = affiliates.sums(p), list(p.payouts.all()[:30])
        recruits = list(p.recruits.order_by("handle")[:100])
        blocks = [
            facts("", (Label("Account"), p.user.email), (Label("Name"), p.user.name), (Label("Applied"), p.created), (Label("Active since"), p.activated_at), (Label("Phone"), p.phone),
                  (Label("The phone is proven"), bool(proven)), (Label("Website"), link(p.website) if p.website else ""),
                  (Label("Brought in by"), opens("affiliate", p.superaffiliate.pk, p.superaffiliate.handle) if p.superaffiliate else ""), (Label("That affiliate's share"), percent(Decimal(share)) if p.superaffiliate else ""),
                  (Label("Customers of theirs"), Binding.objects.filter(affiliate=p, state=Binding.ACTIVE).count())),
            words(Label("Where they advertise"), p.channels) if p.channels else None, *self.identity(p),
            facts(Label("Paid to"), (Label("Legal name"), p.legal_name), (Label("VAT id"), p.vat_id), (Label("Skrill"), p.skrill_email), (Label("Details"), p.payout_details), (Label("Changed"), p.paid_to_changed),
                  (Label("Pay nothing there before"), p.payouts_from)),
            notes(Label("Seen in their clicks and sales"), [line for line in p.risk_notes.split("\n") if line], "bad" if p.flagged else "") if p.risk_notes else None,
            table(Label("Money"), [Label("Pending"), Label("Held back"), Label("Released next"), Label("Balance"), Label("In a payout to pay"), Label("Paid")],
                  [(money(s["pending"], s["currency"]), money(s["held"], s["currency"]), s["next_release"] or "", money(s["balance"], s["currency"]), money(s["to_pay"], s["currency"]), money(s["paid"], s["currency"]))
                   for s in sums]) if sums else None,
            notes("", [Label("The account is being left: whatever is owed is paid, whatever the minimum.")]) if affiliates.leaving(p) and sums else None,
            table(Label("Payouts"), [Label("Payout"), Label("Up to"), Label("To pay"), Label("State"), Label("Reference")],
                  [(opens("affiliate_payout", o.pk, f"#{o.pk}"), o.until, money(o.gross, o.currency), Label(o.get_state_display()), o.reference) for o in payouts]) if payouts else None,
            table(Label("Commissions"), [Label("Date"), Label("Product"), Label("Earned through"), Label("Calculated on"), Label("Commission"), Label("Held back"), Label("State")],
                  [(c.created, c.order.app_name, self.why(c), money(c.net, c.currency), money(c.amount, c.currency), money(c.held, c.currency) if c.held else "", self.standing(c)) for c in lines],
                  Label("None"), max(0, p.commissions.count() - len(lines))),
            table(Label("Brought in"), [Label("Affiliate"), Label("State")], [(opens("affiliate", r.pk, r.handle), Label(r.get_state_display())) for r in recruits]) if recruits else None,
            table(Label("Reports from merchants"), [Label("Merchant"), Label("Date"), Label("State"), Label("Outcome")],
                  [(opens("affiliate_report", r.pk, r.publisher.name), r.created, Label(r.get_state_display()), r.outcome) for r in p.reports.select_related("publisher")[:50]]) if p.reports.exists() else None,
            *(facts(Label(s.get_kind_display()), (Label("Decided on"), s.at), (Label("Decided by"), s.decided_by.display_name if s.decided_by else ""), (Label("Last day"), s.until), (Label("The rule"), s.rule),
                    (Label("What happened"), s.facts), (Label("Evidence"), s.evidence), (Label("The money"), s.money), (Label("What the affiliate said"), s.statement))
              for s in p.sanctions.select_related("decided_by")[:30]),
            past("affiliate", p.handle)]
        return Sheet(p.handle, p.user.email, self.badges(p), blocks)

    def acts(self, user, p):
        if p is None:
            return []
        acts = []
        if p.state == AffiliateProfile.APPLIED:
            acts += self.review(p)
        if p.state not in (AffiliateProfile.BLOCKED, AffiliateProfile.BANNED):
            acts.append(Act("payout", Label("Make the payout"), lambda asked: self.pay(p, asked), MANAGE, (), Label("For what is due today. No money moves: the payout is paid and marked paid.")))
        ban = p.sanctions.filter(kind=Sanction.BAN).first() if p.state == AffiliateProfile.BANNED else None
        if ban is not None and not ban.settled_at:
            acts.append(Act("settle", Label("Settle the ban"), lambda asked: self.settle(p, asked), MANAGE,
                            (Field("approved", Label("What was approved and is owed"), CHOICE, required=True, value="pay",
                                   options=(("pay", Label("It is paid, in a last payout")), ("forfeit", Label("It is forfeited as well: the terms say so for this rule")))),),
                            Label("Every pending commission and what is held back is forfeited. This is done once."), "danger"))
        if p.state == AffiliateProfile.BLOCKED:
            acts.append(Act("lift", Label("Lift the block"), lambda asked: self.lift(p, asked), MANAGE, (Field("note", Label("Why it is lifted"), LINE, most=300),), "", "main"))
        if p.superaffiliate_id:
            acts.append(Act("super", Label("Change that affiliate's share"), lambda asked: self.share(p, asked), MANAGE,
                            (Field("super_percent", Label("Percent"), AMOUNT, value="" if p.super_percent is None else format(p.super_percent.normalize(), "f"), hint=Label("Empty: the programme's own")),),
                            Label("What the affiliate who brought them in earns on top of their commissions, from the store's fee. Zero: nothing.")))
        if p.state not in (AffiliateProfile.BANNED, AffiliateProfile.CLOSED):
            acts.append(Act("sanction", Label("Block or ban"), lambda asked: self.sanction(p, asked), MANAGE, (
                Field("kind", Label("What"), CHOICE, required=True, value=Sanction.BLOCK, options=((Sanction.BLOCK, Label("Block, for a time or until lifted")), (Sanction.BAN, Label("Ban, for good")))),
                Field("rule", Label("The rule: the clause of the affiliate terms"), LINE, required=True, most=200), Field("facts", Label("What happened, when, and with whose products"), LINES, required=True),
                Field("evidence", Label("Evidence"), LINES), Field("until", Label("A block's last day"), DAY), Field("money", Label("The money: what is taken back, and what is paid"), LINES)),
                Label("Their links earn nothing then, and what is owed is held. They are shown the rule and what happened at once."), "danger"))
        return acts

    def review(self, p: AffiliateProfile) -> list[Act]:
        confirmed = Field("phone_confirmed", Label("I confirmed the phone number myself"), TICK)
        if verification.enabled():
            if verification.missing(p):
                return []

            def take_in(asked: Asked) -> Label:
                affiliates.take_in(p, asked.user, phone_confirmed=asked.values.get("phone_confirmed", False))
                return Label("They are an affiliate now.")
            return [Act("activate", Label("Activate"), take_in, MANAGE, () if verification.phone_proven(p) else (confirmed,),
                        Label("UltraVerify says who they are. What is left is to look at where and how they advertise."), "main")]

        def activate(asked: Asked) -> Label:
            values = dict(asked.values)
            values["id_country"] = tax.clean_country(values["id_country"])
            if not values["id_country"]:
                raise Refused("The issuing country is two letters, such as DE")
            affiliates.activate(p, asked.user, **values)
            return Label("They are an affiliate now.")
        return [Act("activate", Label("Identity checked: activate"), activate, MANAGE, (
            Field("id_name", Label("Name on the document"), LINE, required=True, most=200), Field("id_birth_date", Label("Date of birth"), DAY, required=True),
            Field("id_document", Label("Document"), CHOICE, required=True, options=tuple((key, Label(name)) for key, name in AffiliateProfile.DOCUMENTS)),
            Field("id_country", Label("Issuing country, two letters"), LINE, required=True, most=2), Field("id_expires", Label("Valid until"), DAY), confirmed),
            Label("Look at an identity document in a video call, and write down what it says. No picture of it is kept."), "main")]

    @staticmethod
    def pay(p, asked: Asked):
        made = affiliates.build(timezone.localdate(), asked.user, p)
        p.refresh_from_db()
        if not made and p.payout_waits and p.payouts_from:
            raise Refused(paid_to.why(p) + ". The daily maintenance makes the payout then")
        return Label("The payout is made: pay it, and mark it paid.") if made else Label("Nothing to pay: a balance under the minimum is carried.")

    @staticmethod
    def settle(p, asked: Asked):
        affiliates.settle_ban(p, asked.user, keep_approved=asked["approved"] == "pay")
        return Label("The ban is settled, and on the record.")

    @staticmethod
    def lift(p, asked: Asked):
        affiliates.lift(p, asked.user, asked["note"])
        return Label("The block is lifted.")

    @staticmethod
    def share(p, asked: Asked):
        value = asked["super_percent"]
        if value is not None and (not 0 <= value <= 50 or value.as_tuple().exponent < -2):
            raise Refused("A share is from 0 to 50 percent, with two places at most")
        p.super_percent = value
        p.save(update_fields=["super_percent"])
        affiliates.audit(asked.user, "affiliate.super_percent", "affiliate", p.handle, percent=str(value) if value is not None else "default")
        return Label("Saved.")

    @staticmethod
    def sanction(p, asked: Asked):
        v = asked.values
        affiliates.sanction(p, asked.user, v["kind"], rule=v["rule"], facts=v["facts"], evidence=v["evidence"], until=v["until"], money=v["money"])
        return Label("Done, and on the record.")


@kind
class AffiliateReportKind(Kind):
    kind, area, name = "affiliate_report", "programmes", Label("Merchants' reports")
    filters = (("open", Label("Open")), ("closed", Label("Closed")), ("", Label("All")))

    def on(self):
        return settings.AFFILIATES

    def listing(self, user, state, words_, offset, limit):
        found = AffiliateReport.objects.select_related("publisher", "affiliate")
        if state:
            found = found.filter(state=state)
        return Listing([Row(str(r.pk), r.affiliate.handle, [r.publisher.name, r.created], [state_of(r.get_state_display(), r.state)]) for r in found[offset:offset + limit]], found.count())

    def find(self, pk):
        return AffiliateReport.objects.select_related("publisher", "affiliate", "reported_by", "closed_by").filter(pk=number_of(pk)).first()

    def sheet(self, user, r):
        return Sheet(r.affiliate.handle, r.publisher.name, [state_of(r.get_state_display(), r.state)], [
            facts("", (Label("Affiliate"), opens("affiliate", r.affiliate.pk, r.affiliate.handle)), (Label("Merchant"), opens("publisher", r.publisher.slug, r.publisher.name)),
                  (Label("Reported by"), r.reported_by.display_name if r.reported_by else ""), (Label("Reported"), r.created), (Label("Closed"), r.closed_at), (Label("Closed by"), r.closed_by.display_name if r.closed_by else "")),
            words(Label("What they say the affiliate did"), r.what), words(Label("Evidence"), r.evidence) if r.evidence else None, words(Label("Outcome"), r.outcome) if r.outcome else None])

    def acts(self, user, r):
        if r is None or r.state != AffiliateReport.OPEN:
            return []

        def close(asked: Asked) -> Label:
            affiliates.close_report(r, asked.user, asked["outcome"])
            return Label("The report is closed. The merchant sees the outcome.")
        return [Act("close", Label("Close the report"), close, MANAGE, (Field("outcome", Label("What you found and did"), LINES, required=True),),
                    Label("The merchant reads it. A block or a ban is put on the record on the affiliate's own page."), "main")]


# ----------------------------------------------------------- advertising

def _ad_of(campaign: Campaign):
    """What is looked at before a campaign's ad appears, and the rules for it: none for an app's own."""
    if campaign.is_direct:
        return campaign.direct, direct
    return campaign.look, listing_ads


@kind
class AdKind(Kind):
    kind, area, name = "ad", "programmes", Label("Ads to confirm")
    filters = (("waiting", Label("Waiting")), ("decided", Label("Decided")))

    def on(self):
        return promote.enabled()

    def listing(self, user, state, words_, offset, limit):
        if state == "waiting":
            queue = sorted([*direct.waiting(), *listing_ads.waiting()], key=lambda ad: ad.sent_at)
        else:
            found = Campaign.objects.exclude(Q(direct=None, review=None)).filter(Q(direct__decided_at__isnull=False) | Q(review__decided_at__isnull=False)).select_related("publisher", "app__product", "direct", "review")[:300]
            queue = sorted([ad for ad, _ in map(_ad_of, found) if ad is not None and ad.decided_at], key=lambda ad: ad.decided_at, reverse=True)
        return Listing([Row(str(ad.campaign_id), ad.headline, [ad.campaign.publisher.name, ad.sent_at if state == "waiting" else ad.decided_at], [state_of(ad.get_state_display(), ad.state)])
                        for ad in queue[offset:offset + limit]], len(queue))

    def find(self, pk):
        campaign = Campaign.objects.select_related("publisher", "app__product", "direct", "review").filter(pk=number_of(pk)).first()
        return campaign if campaign is not None and _ad_of(campaign)[0] is not None else None

    def sheet(self, user, campaign):
        ad, rules = _ad_of(campaign)
        publisher, balance = campaign.publisher, promote.balance_of(campaign.publisher)
        rows = [(Label("Advertiser"), opens("publisher", publisher.slug, publisher.name)), (Label("State"), Label(publisher.standing))]
        if campaign.is_direct:
            shown = [pictures(Label("The ad"), [(address(ad.image.url), ad.headline)]), words(ad.headline, ad.text)]
            closed = direct.missing_in(ad)
            rows += [(Label("Leads to"), link(ad.link)), (Label("Shops"), ", ".join(ad.shop_names)), (Label("No open place in"), ", ".join(closed)), (Label("Shown in"), promote.lists_of(ad))]
        else:
            app = campaign.app
            shown = [pictures(Label("The ad"), [(address(app.icon.url), app.name)] if app.icon else []), words(app.name, app.summary)]
            rows += [(Label("Leads to"), opens("product", app.app_id, app.name)), (Label("Shop"), Label(app.product.shop_name)), (Label("Places"), ", ".join(place.name for place in campaign.placements.all()))]
        rows += [(Label("Begins"), campaign.starts), (Label("Ends"), campaign.ends or Label("When it is stopped")), (Label("Budget a day"), money(campaign.daily_budget, settings.PROMOTE_CURRENCY)),
                 (Label("Balance"), money(balance.amount, settings.PROMOTE_CURRENCY)), (Label("Campaign"), opens("campaign", campaign.pk, campaign.name))]
        decided = None
        if ad.state != DirectAd.WAITING:
            decided = facts(Label("The decision"), (Label("Decided on"), ad.decided_at), (Label("Decided by"), str(ad.decided_by or "")), (Label("Message"), ad.message),
                            (Label("Now"), promote.standing(campaign, balance.amount)[1]))
        return Sheet(ad.headline, publisher.name, [state_of(ad.get_state_display(), ad.state)], [
            *shown, facts("", *rows),
            table(Label("Checked by the store"), [Label("What"), Label("What was found"), ""], [(Label(what), found, Label("All right") if state == "ok" else Label("Look at it")) for state, what, found in rules.checks(ad)]),
            decided, past("campaign", str(campaign.pk))], version=ad.version)

    def acts(self, user, campaign):
        if campaign is None:
            return []
        ad, rules = _ad_of(campaign)
        if ad.state != DirectAd.WAITING or campaign.state == Campaign.ENDED:
            return []

        def decide(action: str):
            def run(asked: Asked) -> Label:
                rules.decide(ad, asked.user, action, asked["message"], asked.version)
                return Label("Decided. The advertiser reads it by mail.")
            return run
        needed, mailed = Field("message", Label("Message to the advertiser"), LINES, required=True), Label("The message is mailed to the advertiser.")
        return [Act("confirm", Label("Confirm, and let it run"), decide("confirm"), MANAGE, (Field("message", Label("Message to the advertiser"), LINES),), mailed, "main"),
                Act("change", Label("Ask for a change"), decide("change"), MANAGE, (needed,), mailed), Act("refuse", Label("Refuse"), decide("refuse"), MANAGE, (needed,), mailed, "danger")]


def _grant(publisher: Publisher, asked: Asked) -> Label:
    amount = asked["amount"]
    if not 0 < amount <= 10000 or amount.as_tuple().exponent < -2:
        raise Refused("A voucher is an amount of money, 10000 at most")
    note = asked["note"] or "A voucher from the store"
    with transaction.atomic():
        promote.balance_of(publisher)
        Balance.objects.select_for_update().get(publisher=publisher)
        # The answer to the first may have been lost on the way: pressed again, it is not given again.
        if LedgerEntry.objects.filter(publisher=publisher, kind=LedgerEntry.VOUCHER, amount=amount, note=note[:300], actor=asked.user, created__gt=timezone.now() - TWICE).exists():
            raise Refused("You granted them exactly this a moment ago. If they are to have it a second time, write another note", "already_made", 409)
        promote.credit(publisher, LedgerEntry.VOUCHER, amount, note, asked.user)
    return Label("The voucher is in their balance.")


VOUCHER = (Field("amount", Label("Amount"), AMOUNT, required=True), Field("note", Label("Note"), LINE, most=200))
VOUCHER_SAYS = Label("A balance granted by the store: a publisher's first, or a goodwill credit.")


@kind
class CampaignKind(Kind):
    kind, area, name = "campaign", "programmes", Label("Campaigns")
    filters = (("", Label("All campaigns")), ("active", Label("Running")), ("paused", Label("Paused")), ("ended", Label("Ended")), ("stopped", Label("Stopped by the store")))

    def listing(self, user, state, words_, offset, limit):
        found = Campaign.objects.select_related("app", "publisher", "direct")
        if state == "stopped":
            found = found.filter(stopped=True)
        elif state:
            found = found.filter(state=state, stopped=False)
        blocks, currency = [], settings.PROMOTE_CURRENCY
        if not promote.enabled():
            blocks.append(notes("", [Label("Advertising is switched off: no publisher sees it and no ad is shown.")], "wait"))
        if not promote.topups_open()[0]:
            blocks.append(notes("", [promote.topups_open()[1]], "wait"))
        if not state and not offset:
            sums = promote.revenue()
            blocks += [facts(Label("Revenue"), (Label("Today"), money(sums["today"]["spent"], currency)), (Label("In 30 days"), money(sums["total"]["spent"], currency)), (Label("Shown"), sums["total"]["shown"]),
                             (Label("Clicks"), sums["total"]["clicks"]), (Label("Clicks that did not count"), sums["total"]["invalid"])),
                       *(table(title, [head, Label("Shown"), Label("Clicks"), Label("Spent")], [(row["label"], row["shown"], row["clicks"], money(row["spent"], currency)) for row in sums[key]])
                         for title, head, key in ((Label("By place, in 30 days"), Label("Place"), "by_place"), (Label("By day"), Label("Day"), "by_day")) if sums[key])]
        return Listing([Row(str(c.pk), c.title, [c.publisher.name, money(c.spent, currency)], [self.state(c)]) for c in found[offset:offset + limit]], found.count(), blocks)

    @staticmethod
    def state(c: Campaign) -> dict:
        return badge(Label("Stopped by the store"), "bad") if c.stopped else badge(Label(c.get_state_display()), "good" if c.state == Campaign.ACTIVE else "")

    def find(self, pk):
        return Campaign.objects.select_related("app", "publisher", "direct", "review").filter(pk=number_of(pk)).first()

    def sheet(self, user, c):
        currency, balance, ad = settings.PROMOTE_CURRENCY, promote.balance_of(c.publisher).amount, _ad_of(c)[0]
        clicks = [(click.at, click.placement.name, money(click.price, currency), Label("Yes") if click.valid else Label("No"), click.reason) for click in c.clicks.select_related("placement").order_by("-at", "-pk")[:50]]
        return Sheet(c.title, c.publisher.name, [self.state(c)], [
            facts("", (Label("Now"), promote.standing(c, balance)[1]), (Label("Campaign"), c.name), (Label("Publisher"), opens("publisher", c.publisher.slug, c.publisher.name)),
                  (Label("Advertisement"), opens("ad", c.pk, ad.headline) if ad is not None else ""), (Label("Leads to"), opens("app", c.app.app_id, c.app.name) if c.app and not c.of_a_product else ""),
                  (Label("Why it is stopped"), c.stop_reason if c.stopped else ""), (Label("Budget a day"), money(c.daily_budget, currency)), (Label("Budget in total"), money(c.total_budget, currency) if c.total_budget else ""),
                  (Label("Spent"), money(c.spent, currency)), (Label("Balance"), money(balance, currency)), (Label("Begins"), c.starts), (Label("Ends"), c.ends), (Label("Places"), ", ".join(str(p) for p in c.placements.all()))),
            table(Label("The last clicks"), [Label("When"), Label("Place"), Label("Price"), Label("Counted"), Label("Why not")], clicks, Label("No click yet.")),
            past("campaign", str(c.pk))])

    def acts(self, user, c):
        if c is None:
            def voucher(asked: Asked) -> Label:
                publisher = Publisher.objects.filter(slug=asked["publisher"], state__in=Publisher.ADVERTISING).first()
                if publisher is None:
                    raise Refused("There is no such publisher, or they may not advertise")
                return _grant(publisher, asked)
            return [Act("voucher", Label("Grant a voucher"), voucher, MANAGE, (Field("publisher", Label("Publisher id"), LINE, required=True, most=80), *VOUCHER), VOUCHER_SAYS)]

        def stop(asked: Asked) -> Label:
            promote.stop(c, asked.user, not c.stopped, "" if c.stopped else asked["reason"])
            return Label("Saved.")

        def credit(asked: Asked) -> Label:
            click = c.clicks.select_related("campaign__publisher").filter(pk=number_of(asked["click"])).first()
            if click is None:
                raise Refused("There is no such click any more")
            promote.invalidate(click, asked.user)
            return Label("The click's price went back to the balance.")
        counted = list(c.clicks.filter(valid=True).select_related("placement").order_by("-at", "-pk")[:50])
        acts = [Act("release", Label("Let it run again"), stop, MANAGE, (), "", "main") if c.stopped else
                Act("stop", Label("Stop it"), stop, MANAGE, (Field("reason", Label("Reason"), LINES, required=True, most=300),), Label("No ad of it is shown from now on. The publisher reads the reason."), "danger")]
        if counted:
            acts.append(Act("credit", Label("Credit a click"), credit, MANAGE, (
                Field("click", Label("The click"), CHOICE, required=True,
                      options=tuple((str(click.pk), f"{timezone.localtime(click.at):%Y-%m-%d %H:%M}  {click.placement.name}  {click.price:.2f} {settings.PROMOTE_CURRENCY}") for click in counted)),),
                Label("For a click that should not have counted. Its price goes back to the publisher's balance.")))
        if c.publisher.state in Publisher.ADVERTISING:
            acts.append(Act("voucher", Label("Grant a voucher"), lambda asked: _grant(c.publisher, asked), MANAGE, VOUCHER, VOUCHER_SAYS))
        return acts


@kind
class PlacementKind(Kind):
    kind, area, name = "placement", "programmes", Label("Places for ads")

    def listing(self, user, state, words_, offset, limit):
        found = Placement.objects.all()
        return Listing([Row(p.key, str(p), [money(p.floor, settings.PROMOTE_CURRENCY)], [self.state(p)]) for p in found[offset:offset + limit]], found.count())

    @staticmethod
    def state(p: Placement) -> dict:
        return badge(Label(p.get_state_display()), {"open": "good", "closed": "bad"}.get(p.state, "")) if p.has_page else badge(Label("No page shows it yet"))

    def find(self, pk):
        return Placement.objects.filter(key=pk).first()

    def sheet(self, user, p):
        return Sheet(p.name, p.area_name, [self.state(p)], [
            facts("", (Label("Its name for a program"), p.key), (Label("Shop"), Label(p.area_name)), (Label("What an ad looks like there"), p.shows), (Label("Ads at the most"), p.slots),
                  (Label("The least a click costs"), money(p.floor, settings.PROMOTE_CURRENCY)), (Label("Campaigns here"), p.campaigns.filter(state=Campaign.ACTIVE).count())),
            past("placement", p.key)])

    def acts(self, user, p):
        if p is None:
            waiting = {p.area for p in Placement.objects.filter(state=Placement.PLANNED) if p.has_page}
            if not waiting:
                return []

            def open_(asked: Asked) -> Label:
                promote.open_area(asked["area"], asked.user)
                return Label("Its places are open.")
            return [Act("open", Label("Open a shop's places"), open_, MANAGE, (Field("area", Label("Shop"), CHOICE, required=True, options=tuple((key, Label(name)) for key, name in AREAS if key in waiting)),),
                        Label("Every place of the shop that was never open, at the prices it has now. Look at the prices first."), "main")]

        def save(asked: Asked) -> Label:
            slots = asked["slots"]
            promote.set_placement(p, asked["floor"], slots, asked.values.get("state") or p.state, asked.user)
            return Label("Saved.")
        states = tuple((key, Label(name)) for key, name in Placement.STATES if key != Placement.PLANNED or p.state == Placement.PLANNED)
        return [Act("save", Label("Change it"), save, MANAGE, (
            Field("slots", Label("Ads at the most"), LINE, required=True, value=str(p.slots), most=2), Field("floor", Label("The least a click costs"), AMOUNT, required=True, value=f"{p.floor:.2f}"),
            *((Field("state", Label("State"), CHOICE, required=True, value=p.state, options=states),) if p.has_page else ())), "", "main")]


@kind
class PolicyKind(Kind):
    kind, area, name = "ad_policy", "programmes", Label("Advertising policy")

    def listing(self, user, state, words_, offset, limit):
        current = PolicyVersion.current()
        found = PolicyVersion.objects.order_by("-version")
        none = [notes("", [Label("No policy is in force: publishers advertise without accepting one. A text is prepared. No lawyer has read it.")], "wait")] if current is None else []
        return Listing([Row(str(v.version), f"{v.version}", [v.in_force_from, v.changes[:120]], [badge(Label("In force"), "good")] if current is not None and v.pk == current.pk else []) for v in found[offset:offset + limit]],
                       found.count(), none)

    def find(self, pk):
        return PolicyVersion.objects.filter(version=number_of(pk)).first()

    def sheet(self, user, v):
        current = PolicyVersion.current()
        return Sheet(several(self.name, v.version), "", [badge(Label("In force"), "good")] if current is not None and current.pk == v.pk else [], [
            facts("", (Label("Version"), v.version), (Label("In force since"), v.in_force_from), (Label("Accepted by"), PolicyAcceptance.objects.filter(version=v.version).count())),
            words(Label("What changed"), v.changes) if v.changes else None, words(Label("The text"), v.text)])

    def acts(self, user, v):
        if v is not None:
            return []
        current = PolicyVersion.current()

        def put(asked: Asked) -> Label:
            promote.put_policy_in_force(asked["text"], asked.values.get("changes", ""), asked.user)
            return Label("It is in force. Advertisers accept it where they send or change an ad.")
        fields = [Field("text", Label("The text"), LINES, required=True, value=current.text if current else PREPARED, most=60000)]
        if current:
            fields.append(Field("changes", Label("What changed"), LINES, required=True, hint=Label("Every advertiser reads it before they accept")))
        return [Act("put", Label("Write the next version") if current else Label("Read the prepared text, and put it in force"), put, MANAGE, tuple(fields),
                    Label("Every running ad waits until its advertiser has accepted it. A version in force is not changed: the next one replaces it."), "main")]


@kind
class SettingKind(Kind):
    kind, area, name = "ad_setting", "programmes", Label("Ad settings")
    SAYS = {"results_per_ad": Label("At most one ad for this many results on a page."), "auto_factor": Label("A campaign with no highest price offers the least price times this."),
            "attribution_days": Label("An install or an order counts for a click this many days back."), "click_days": Label("How many days a click is kept."),
            "burst_clicks": Label("More clicks than this on one campaign from one address in ten minutes do not count."), "low_balance": Label("The publisher is mailed once when their balance is under this."),
            "min_topup": Label("The least that is paid into a balance at once."), "new_daily_cap": Label("The most a publisher new to advertising spends a day."),
            "new_days": Label("How many days a publisher is new to advertising."), "pacing": Label("1: a day's budget is spread over the day. 0: it is not."),
            "small_numbers": Label("A line of a report with fewer showings than this is folded into the others."), "relevance_floor": Label("How much of a search, in percent, a listing must hold to be shown for it."),
            "max_keywords": Label("The most search words of a campaign.")}

    def listing(self, user, state, words_, offset, limit):
        names = list(promote.DEFAULTS)
        return Listing([Row(name, self.SAYS.get(name, name), [promote.setting(name), name], []) for name in names[offset:offset + limit]], len(names))

    def find(self, pk):
        return pk if pk in promote.DEFAULTS else None

    def sheet(self, user, name):
        return Sheet(self.SAYS.get(name, name), name, [], [facts("", (Label("Value"), promote.setting(name)), (Label("Unless set"), promote.DEFAULTS[name])), past("promote", name)])

    def acts(self, user, name):
        if name is None:
            return []

        def save(asked: Asked) -> Label:
            promote.set_setting(name, asked["value"], asked.user)
            return Label("Saved.")
        return [Act("save", Label("Change it"), save, MANAGE, (Field("value", Label("Value"), LINE, required=True, value=promote.setting(name), most=20),), "", "main")]

