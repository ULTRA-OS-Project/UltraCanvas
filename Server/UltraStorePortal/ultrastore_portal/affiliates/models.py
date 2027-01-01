"""UltraAffiliates, phase 1 of Docs/Research/UltraAffiliatesDesignProposal.md:
the affiliate, the merchant's boost, a click on an affiliate's link, the
commission a sale earns, what was paid, and the record of a block or a ban.

Version: 0.30.0 - Commission.awaits_delivery
Version: 0.13.0 - the rest of phase 3: a ban's settlement (Commission.FORFEITED,
                  Sanction.settled_*); the self-billed credit note of a payout
                  (AffiliatePayout.document_*); paying through Skrill
                  (AffiliateProfile.skrill_email, AffiliatePayout.skrill_email);
                  the merchant's report (AffiliateReport); the risk score the
                  daily maintenance writes (AffiliateProfile.risk_*)
Version: 0.12.0 - phase 3, the money: Holdback; a payout is made for what is
                  due up to a day and marked paid afterwards (state, until);
                  a commission's approved_on, the line a reversal takes back
                  and what of it the holdback covered
Version: 0.11.0 - phase 2: Binding, OrderVisit; an Attribution's and a
                  Commission's basis may be the bound customer
Version: 0.10.0
"""

from __future__ import annotations

import secrets
from decimal import Decimal

from django.conf import settings
from django.core.validators import MaxValueValidator, MinValueValidator, RegexValidator
from django.db import models
from django.utils import timezone

from ..billing import parcels
from ..billing.models import Order, Payment
from ..store import constants
from ..store.models import App, PaidTo, Publisher

HANDLE_VALIDATOR = RegexValidator(r"^[A-Za-z0-9._]{3,32}$", "3 to 32 letters, digits, dots or underscores.")


def _token() -> str:
    return secrets.token_urlsafe(18)


class AffiliateProfile(PaidTo):
    """A person as an affiliate: one profile per account, and per person."""

    APPLIED, ACTIVE, PAUSED, BLOCKED, BANNED, CLOSED = "applied", "active", "paused", "blocked", "banned", "closed"
    STATES = [(APPLIED, "Waiting for the review"), (ACTIVE, "Active"), (PAUSED, "Paused"), (BLOCKED, "Blocked"),
              (BANNED, "Banned"), (CLOSED, "Closed")]
    DOCUMENTS = [("passport", "Passport"), ("id_card", "Identity card"), ("other", "Another official document")]

    user = models.OneToOneField(settings.AUTH_USER_MODEL, on_delete=models.PROTECT, related_name="affiliate")
    handle = models.CharField(max_length=32, unique=True, validators=[HANDLE_VALIDATOR],
                              help_text="Your public name as an affiliate; your links carry it. 3 to 32 letters, digits, dots or underscores.")
    state = models.CharField(max_length=16, choices=STATES, default=APPLIED, db_index=True)
    state_before = models.CharField(max_length=16, blank=True, help_text="What it was before the account was closed or the profile blocked.")
    website = models.URLField(blank=True, help_text="Where you publish, if it is a website.")
    channels = models.TextField(blank=True, max_length=1000, help_text="Where and how you will advertise: a blog, a channel, a newsletter ...")
    legal_name = models.CharField(max_length=200, blank=True, help_text="The name your payouts go to: yours, or your company's.")
    vat_id = models.CharField("VAT id", max_length=32, blank=True, help_text="If you have one.")
    payout_details = models.TextField(blank=True, max_length=500, help_text="Where your commission is paid: the account holder and IBAN (with the BIC outside the SEPA area).")
    skrill_email = models.EmailField("Skrill address", blank=True, help_text="The address of your Skrill account, if you want to be paid through Skrill rather than by transfer.")
    terms_accepted_at = models.DateTimeField(null=True, blank=True)
    # The phone number, proven by a texted code (texts.py) or confirmed by
    # the operator at the review where the portal cannot send a text.
    phone = models.CharField(max_length=32, blank=True, help_text="With the country's code: +49 170 1234567.")
    phone_verified_at = models.DateTimeField(null=True, blank=True)
    phone_code_hash = models.CharField(max_length=128, blank=True)
    phone_code_expires = models.DateTimeField(null=True, blank=True)
    phone_code_tries = models.PositiveSmallIntegerField(default=0)
    # The identity check's result. No picture of a document is kept: the
    # operator looks at it and writes down what it says. With UltraVerify the
    # check is made there, and nothing of it is here but its day and a keyed
    # hash of the person, by which a second profile is found (verification.py).
    person_hash = models.CharField(max_length=64, blank=True, db_index=True, editable=False)
    verify_told = models.DateField(null=True, blank=True, editable=False)
    id_name = models.CharField("name on the document", max_length=200, blank=True)
    id_birth_date = models.DateField("date of birth", null=True, blank=True)
    id_document = models.CharField("document", max_length=16, choices=DOCUMENTS, blank=True)
    id_country = models.CharField("issuing country", max_length=2, blank=True)
    id_expires = models.DateField("valid until", null=True, blank=True)
    id_checked_at = models.DateTimeField(null=True, blank=True)
    id_checked_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    # Whoever brought this affiliate in earns a share of each commission, on
    # top of it. Set once, when the profile is made; null: nobody.
    superaffiliate = models.ForeignKey("self", null=True, blank=True, on_delete=models.SET_NULL, related_name="recruits")
    super_percent = models.DecimalField(max_digits=5, decimal_places=2, null=True, blank=True,
                                        validators=[MinValueValidator(0), MaxValueValidator(50)],
                                        help_text="The superaffiliate's share of this affiliate's commissions; empty: the programme's.")
    created = models.DateTimeField(auto_now_add=True)
    activated_at = models.DateTimeField(null=True, blank=True)
    # What the daily maintenance makes of the clicks and the sales (stats.py,
    # risk): points, and the findings behind them, for the operator's eye.
    # A score decides nothing by itself.
    risk_score = models.PositiveSmallIntegerField(default=0)
    risk_notes = models.TextField(blank=True)
    risk_checked = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["handle"]

    def __str__(self) -> str:
        return self.handle

    @property
    def active(self) -> bool:
        return self.state == self.ACTIVE

    @property
    def identified(self) -> bool:
        return bool(self.phone_verified_at and self.id_checked_at)

    @property
    def flagged(self) -> bool:
        return self.risk_score >= RISK_FLAG


RISK_FLAG = 3   # the score from which the operator's list marks an affiliate


class Boost(models.Model):
    """What a merchant adds to the programme's base commission, to have
    something sold: a percentage of the net price, taken from the
    merchant's own proceeds. The most specific one in force counts."""

    ALL, CATEGORY, APP = "all", "category", "app"
    SCOPES = [(APP, "One app"), (CATEGORY, "A category"), (ALL, "Everything we sell")]

    publisher = models.ForeignKey(Publisher, on_delete=models.CASCADE, related_name="boosts")
    scope = models.CharField(max_length=16, choices=SCOPES, default=APP)
    app = models.ForeignKey(App, null=True, blank=True, on_delete=models.CASCADE, related_name="boosts")
    category = models.CharField(max_length=32, choices=constants.CATEGORIES, blank=True)
    percent = models.DecimalField(max_digits=5, decimal_places=2)
    renewals = models.BooleanField("also on a subscription's renewals", default=False)
    valid_from = models.DateField(null=True, blank=True)
    valid_until = models.DateField(null=True, blank=True)
    saved_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        what = self.app.name if self.app_id else (self.get_category_display() if self.scope == self.CATEGORY else "everything")
        return f"{self.publisher}: +{self.percent} % on {what}"


class Click(models.Model):
    """An affiliate's link, followed: to a product, or to the shop. Kept
    for the days a link counts, then gone but for the day's count."""

    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.CASCADE, related_name="clicks")
    app = models.ForeignKey(App, null=True, blank=True, on_delete=models.CASCADE, related_name="+")
    label = models.CharField(max_length=32, blank=True)
    token = models.CharField(max_length=40, unique=True, default=_token)
    at = models.DateTimeField(auto_now_add=True, db_index=True)

    class Meta:
        ordering = ["-id"]


class ClickDay(models.Model):
    """The clicks of a day, counted: what is left of them after their time."""

    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.CASCADE, related_name="click_days")
    app = models.ForeignKey(App, null=True, blank=True, on_delete=models.CASCADE, related_name="+")
    label = models.CharField(max_length=32, blank=True)
    day = models.DateField(db_index=True)
    clicks = models.PositiveIntegerField(default=0)

    class Meta:
        constraints = [models.UniqueConstraint(fields=["affiliate", "app", "label", "day"], name="one_count_per_link_and_day")]


class Binding(models.Model):
    """A customer and the affiliate who brought them: every later purchase
    of the customer's earns that affiliate the base. One active or
    suspended row per customer; a binding that ended stays as its history."""

    ACTIVE, SUSPENDED, ENDED = "active", "suspended", "ended"
    STATES = [(ACTIVE, "Active"), (SUSPENDED, "Suspended"), (ENDED, "Ended")]
    SIGNUP, FIRST_ORDER, WON_BACK = "signup", "first_order", "won_back"
    THROUGH = [(SIGNUP, "Signed up through the affiliate's link"), (FIRST_ORDER, "First purchase through the affiliate's link"),
               (WON_BACK, "Won back after six months without a purchase")]

    customer = models.ForeignKey(settings.AUTH_USER_MODEL, on_delete=models.CASCADE, related_name="affiliate_bindings")
    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="bindings")
    through = models.CharField(max_length=16, choices=THROUGH)
    state = models.CharField(max_length=16, choices=STATES, default=ACTIVE, db_index=True)
    ended_because = models.CharField(max_length=32, blank=True, help_text="won_back, affiliate_banned, affiliate_erased")
    created = models.DateTimeField(auto_now_add=True)
    ended = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["-id"]
        constraints = [models.UniqueConstraint(fields=["customer"], condition=~models.Q(state="ended"), name="one_binding_in_force_per_customer")]

    def __str__(self) -> str:
        return f"customer {self.customer_id} -> {self.affiliate} ({self.state})"


class OrderVisit(models.Model):
    """The last affiliate's link an order's buyer followed before buying,
    whatever it led to: what a new customer's binding and a win-back go by."""

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="affiliate_visit")
    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.CASCADE, related_name="+")
    clicked_at = models.DateTimeField()


class Attribution(models.Model):
    """Who an order credits: the affiliate whose link to the product it
    followed, or - with no such link - the affiliate its buyer is bound to.
    A subscription's renewals credit whoever its first payment did."""

    PRODUCT_LINK, BOUND_CUSTOMER = "product_link", "bound_customer"

    order = models.OneToOneField(Order, on_delete=models.CASCADE, related_name="affiliate_attribution")
    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="attributions")
    basis = models.CharField(max_length=16, default=PRODUCT_LINK)
    binding = models.ForeignKey(Binding, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    label = models.CharField(max_length=32, blank=True)
    clicked_at = models.DateTimeField(null=True, blank=True)
    created = models.DateTimeField(auto_now_add=True)


class AffiliatePayout(models.Model):
    """What the store owes an affiliate for everything due up to a day, in
    one currency, and whether it was paid: the affiliate's statement. The
    portal moves no money: the operator pays, and says here that it is
    done, with the transfer's reference."""

    OPEN, PAID = "open", "paid"
    STATES = [(OPEN, "To pay"), (PAID, "Paid")]

    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="payouts")
    currency = models.CharField(max_length=3)
    until = models.DateField(null=True, blank=True, help_text="The last day whose commissions are in it.")
    amount = models.DecimalField(max_digits=11, decimal_places=2)
    state = models.CharField(max_length=8, choices=STATES, default=OPEN, db_index=True)
    # Made under the minimum because the affiliate's account is being left.
    regardless = models.BooleanField(default=False)
    details = models.TextField(blank=True, help_text="Where the affiliate is paid, as it stood when the payout was made.")
    reference = models.CharField(max_length=120, blank=True)
    note = models.CharField(max_length=300, blank=True)
    # Where Skrill pays it, as the profile said when the payout was made;
    # empty: by transfer, as `details` say.
    skrill_email = models.EmailField(blank=True)
    # The self-billed credit note the payout is to the affiliate (documents.py):
    # numbered in the invoices' series when the seller's tax details are
    # configured, with everything on it as it stood. The payout's amount is
    # the remuneration before VAT; what is transferred is the gross.
    document_no = models.CharField(max_length=32, blank=True, db_index=True)
    document_issued = models.DateField(null=True, blank=True)
    document_recipient = models.TextField(blank=True, help_text="The affiliate's legal name and VAT id, as they stood.")
    document_vat_percent = models.DecimalField(max_digits=5, decimal_places=2, default=0)
    document_vat = models.DecimalField(max_digits=11, decimal_places=2, default=0)
    document_note = models.CharField(max_length=300, blank=True)
    created = models.DateTimeField(default=timezone.now)
    created_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    paid_at = models.DateTimeField(null=True, blank=True)
    paid_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.affiliate} {self.amount} {self.currency} until {self.until}"

    @property
    def gross(self) -> Decimal:
        """What is transferred: the amount, plus the VAT the document adds."""
        return self.amount + self.document_vat

    @property
    def vat_percent_text(self) -> str:
        return format(self.document_vat_percent.normalize(), "f")


class Commission(models.Model):
    """One line of an affiliate's earnings, for one payment: what a sale or
    a renewal earned, or what a refund or a chargeback took back (a line
    below zero). A superaffiliate's share is a line of its own, naming the
    line it is a share of."""

    PRODUCT_LINK, BOUND_CUSTOMER, SUPER = "product_link", "bound_customer", "super"
    BASES = [(PRODUCT_LINK, "Product link"), (BOUND_CUSTOMER, "Your customer"), (SUPER, "Superaffiliate's share")]
    PENDING, APPROVED, REVERSAL, FORFEITED = "pending", "approved", "reversal", "forfeited"
    STATES = [(PENDING, "Pending"), (APPROVED, "Approved"), (REVERSAL, "Given back"), (FORFEITED, "Forfeited by a ban")]

    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="commissions")
    payment = models.ForeignKey(Payment, on_delete=models.PROTECT, related_name="commissions")
    order = models.ForeignKey(Order, on_delete=models.PROTECT, related_name="commissions")
    basis = models.CharField(max_length=16, choices=BASES)
    share_of = models.ForeignKey("self", null=True, blank=True, on_delete=models.PROTECT, related_name="shares")
    # For a bound customer's purchase: the binding, whose number is all the
    # affiliate learns of who bought. Gone with the customer's account.
    binding = models.ForeignKey("Binding", null=True, blank=True, on_delete=models.SET_NULL, related_name="commissions")
    label = models.CharField(max_length=32, blank=True)
    # What it was reckoned on and with, as it stood: the net amount, the
    # programme's base and the merchant's boost in percent, and who pays what.
    net = models.DecimalField(max_digits=9, decimal_places=2)
    base_percent = models.DecimalField(max_digits=5, decimal_places=2, default=0)
    boost_percent = models.DecimalField(max_digits=5, decimal_places=2, default=0)
    operator_part = models.DecimalField(max_digits=9, decimal_places=2, default=0)
    merchant_part = models.DecimalField(max_digits=9, decimal_places=2, default=0)
    amount = models.DecimalField(max_digits=9, decimal_places=2)
    currency = models.CharField(max_length=3)
    state = models.CharField(max_length=16, choices=STATES, default=PENDING, db_index=True)
    approve_after = models.DateField(null=True, blank=True)
    approved_on = models.DateField(null=True, blank=True)
    # Of a line that takes back: the line it takes from, and how much of it
    # that line's holdback covered (the rest comes off the balance).
    reverses = models.ForeignKey("self", null=True, blank=True, on_delete=models.PROTECT, related_name="reversals")
    from_holdback = models.DecimalField(max_digits=9, decimal_places=2, default=0)
    # The payout that paid it: of an approved line, all but its holdback.
    payout = models.ForeignKey(AffiliatePayout, null=True, blank=True, on_delete=models.PROTECT, related_name="lines")
    created = models.DateTimeField(auto_now_add=True)

    class Meta:
        ordering = ["-id"]
        constraints = [models.UniqueConstraint(fields=["payment", "affiliate", "basis"], name="one_line_per_payment_affiliate_and_basis")]

    @property
    def percent_text(self) -> str:
        return format((self.base_percent + self.boost_percent).normalize(), "f")

    @property
    def awaits_delivery(self) -> bool:
        """Pending on hardware that is not there yet: the days until it is
        approved have not begun."""
        return self.state == self.PENDING and bool(parcels.waits_for(self.order))

    @property
    def held(self) -> Decimal:
        """What of an approved line was put into the holdback."""
        row = getattr(self, "holdback", None) if self.state == self.APPROVED else None
        return row.amount if row is not None else Decimal("0.00")

    @property
    def payable(self) -> Decimal:
        """What the line adds to the balance: a commission less its
        holdback; of what was taken back, the part the holdback did not
        cover; nothing of a line a ban's settlement forfeited."""
        if self.state == self.REVERSAL:
            return self.amount + self.from_holdback
        if self.state == self.FORFEITED:
            return Decimal("0.00")
        return self.amount - self.held


class Holdback(models.Model):
    """The part of an approved commission the store keeps back against a
    refund or a chargeback that comes late: a share of what was left of the
    commission when it was approved, until a day counted from the sale. What
    is taken back in that time comes out of it first; what is left on the
    day is released into the balance, and paid with the next payout."""

    commission = models.OneToOneField(Commission, on_delete=models.PROTECT, related_name="holdback")
    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="holdbacks")
    currency = models.CharField(max_length=3)
    percent = models.DecimalField(max_digits=5, decimal_places=2)
    amount = models.DecimalField(max_digits=9, decimal_places=2)
    taken = models.DecimalField(max_digits=9, decimal_places=2, default=0)
    release_on = models.DateField(db_index=True)
    released_on = models.DateField(null=True, blank=True)
    payout = models.ForeignKey(AffiliatePayout, null=True, blank=True, on_delete=models.PROTECT, related_name="releases")

    class Meta:
        ordering = ["release_on", "id"]

    @property
    def left(self) -> Decimal:
        return self.amount - self.taken


class TextSent(models.Model):
    """A text handed to the gateway: for whom, to which number, when. What
    the limits count by (services.send_phone_code) - every text is the
    operator's money, and a store that texts on request is paid for by its
    operator to whoever asks often enough. The number is kept as a keyed
    digest, never as itself; a row goes after a month."""

    affiliate = models.ForeignKey(AffiliateProfile, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    number_digest = models.CharField(max_length=64, db_index=True)
    sent = models.DateTimeField(default=timezone.now, db_index=True)

    class Meta:
        ordering = ["-id"]
        verbose_name_plural = "texts sent"


class Sanction(models.Model):
    """A block, a ban, or a block lifted: one row each, never edited. What
    the operator keeps, and what the affiliate is given on request."""

    BLOCK, BAN, LIFT = "block", "ban", "lift"
    KINDS = [(BLOCK, "Blocked"), (BAN, "Banned"), (LIFT, "Block lifted")]

    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.PROTECT, related_name="sanctions")
    kind = models.CharField(max_length=8, choices=KINDS)
    rule = models.CharField(max_length=200, help_text="The clause of the affiliate terms.")
    facts = models.TextField(help_text="What happened, when, with which merchant's products.")
    evidence = models.TextField(blank=True, help_text="What the decision rests on. Kept; shown to the affiliate except where it names somebody else.")
    until = models.DateField(null=True, blank=True, help_text="A block's last day; empty: until it is lifted.")
    money = models.TextField(blank=True, help_text="Which commissions are taken back, and what is paid.")
    statement = models.TextField(blank=True, help_text="What the affiliate said, an appeal and its outcome.")
    decided_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    at = models.DateTimeField(auto_now_add=True)
    # A ban's settlement (services.settle_ban): whether what was approved and
    # owed is paid out or forfeited with the rest, and when it was done.
    settled_at = models.DateTimeField(null=True, blank=True)
    settled_keeps_approved = models.BooleanField(default=True)

    class Meta:
        ordering = ["-id"]


class AffiliateReport(models.Model):
    """A merchant's report of an affiliate to the operator: what the
    affiliate did with the merchant's products - a misleading page, a bid
    on the merchant's name, spam - for the operator to look at. The
    merchant cannot decline a commission; this is the way instead."""

    OPEN, CLOSED = "open", "closed"
    STATES = [(OPEN, "Open"), (CLOSED, "Closed")]

    publisher = models.ForeignKey(Publisher, on_delete=models.CASCADE, related_name="affiliate_reports")
    affiliate = models.ForeignKey(AffiliateProfile, on_delete=models.CASCADE, related_name="reports")
    reported_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    what = models.TextField(max_length=4000, help_text="What the affiliate did, where, and when.")
    evidence = models.TextField(blank=True, max_length=4000, help_text="Addresses, screenshots described, dates.")
    state = models.CharField(max_length=8, choices=STATES, default=OPEN, db_index=True)
    outcome = models.TextField(blank=True, help_text="What the operator found and did; the merchant reads it.")
    created = models.DateTimeField(auto_now_add=True)
    closed_at = models.DateTimeField(null=True, blank=True)
    closed_by = models.ForeignKey(settings.AUTH_USER_MODEL, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.publisher} on {self.affiliate} ({self.state})"
