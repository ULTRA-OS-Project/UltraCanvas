"""Skrill Quick Checkout (Paysafe): the form that sends the buyer to
Skrill, the status report Skrill posts back, the recurring billing of a
subscription, and the Automated Payments Interface for what the store asks
of Skrill (a refund, the end of a recurring payment).

The buyer is sent by an HTML form POSTed to https://pay.skrill.com with the
fields below (Skrill's Quick Checkout integration guide). Skrill then posts
the outcome to status_url, server to server, with md5sig =
MD5(merchant_id + transaction_id + MD5(secret word).upper() + mb_amount +
mb_currency + status).upper(); that signature, with the amount and the
currency compared to the order, is what the store trusts. The browser's
return to return_url proves nothing and changes nothing.

A subscription is Quick Checkout's recurring billing: the form names
rec_amount, rec_period and rec_cycle, and Skrill posts each later payment
to rec_status_url with the same signature scheme and rec_payment_id.

The store's own requests go to the Automated Payments Interface with the
API password, MD5-hashed: a refund is refund.pl, prepared and then executed
with the session id the preparation gave; a recurring payment is ended
through query.pl. The answers are XML. The transport is a function the
caller hands in, so the tests use a fake and nothing here touches the
network in a test.

Carried over from the earlier payment service (Server/UltraStorePay,
skrill.py 0.2.0; removed 2026-12-04); like there, it is written to Skrill's guides and first meets Skrill itself in a sandbox run.

Version: 0.3.0 - one of several providers (SkrillProvider, `read`); a Skrill
                 that does not answer is an error the caller can show
Version: 0.2.0 - send money (the affiliates' payouts through Skrill)
Version: 0.1.0
"""

from __future__ import annotations

import hashlib
import hmac
import http.client
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
from decimal import Decimal, InvalidOperation
from typing import Callable

from django.conf import settings

from .base import BadSignature, HandOff, NotConfigured, Provider, ProviderError, Purchase, Report

STATUS_PROCESSED = "2"
STATUS_PENDING = "0"
STATUS_CANCELLED = "-1"
STATUS_FAILED = "-2"
STATUS_CHARGEBACK = "-3"

# What a status says of a first payment, and of a subscription's later one.
_FIRST = {STATUS_PROCESSED: Report.PAID, STATUS_CANCELLED: Report.CANCELLED, STATUS_FAILED: Report.FAILED, STATUS_CHARGEBACK: Report.CHARGEBACK}
_LATER = {STATUS_PROCESSED: Report.RENEWED, STATUS_CANCELLED: Report.ENDED, STATUS_FAILED: Report.RENEWAL_FAILED, STATUS_CHARGEBACK: Report.CHARGEBACK}


def checkout_fields(purchase: Purchase, *, pay_to_email: str, base_url: str, rec_grace_days: int = 7) -> dict[str, str]:
    """The Quick Checkout form fields for one purchase; with a cycle the
    recurring billing of a subscription, `renewal` per period after the
    first payment."""
    amount, currency = f"{purchase.amount:.2f}", purchase.currency
    fields = {
        "pay_to_email": pay_to_email,
        "recipient_description": "UltraStore",
        "transaction_id": purchase.reference,
        "return_url": purchase.return_url,
        "return_url_text": "Back to UltraStore",
        "cancel_url": purchase.cancel_url,
        "status_url": f"{base_url}/v1/skrill/status",
        "language": (purchase.language or "EN")[:2].upper(),
        "amount": amount,
        "currency": currency,
        "detail1_description": "For:",
        "detail1_text": purchase.name[:240],
        "detail2_description": "Id:",
        "detail2_text": purchase.detail[:240],
        "merchant_fields": "order_id",
        "order_id": purchase.reference,
    }
    if purchase.email:
        fields["pay_from_email"] = purchase.email
    if purchase.cycle:
        later = f"{purchase.renewal if purchase.renewal is not None else purchase.amount:.2f}"
        fields.update({
            "rec_amount": later,
            "rec_period": "1",
            "rec_cycle": purchase.cycle,
            "rec_grace_period": str(rec_grace_days),
            "rec_status_url": f"{base_url}/v1/skrill/recurring",
            "detail3_description": "Billing:",
            "detail3_text": f"{later} {currency} every {purchase.cycle}",
        })
    return fields


def status_signature(merchant_id: str, transaction_id: str, secret_word: str, mb_amount: str, mb_currency: str, status: str) -> str:
    inner = hashlib.md5(secret_word.encode()).hexdigest().upper()   # noqa: S324 - Skrill's scheme
    return hashlib.md5((merchant_id + transaction_id + inner + mb_amount + mb_currency + status).encode()).hexdigest().upper()   # noqa: S324


def verify_status(fields: dict[str, str], merchant_id: str, secret_word: str) -> bool:
    """Whether a status report's md5sig is Skrill's, for our secret word."""
    expected = status_signature(merchant_id, fields.get("transaction_id", ""), secret_word, fields.get("mb_amount", ""),
                                fields.get("mb_currency", ""), fields.get("status", ""))
    return hmac.compare_digest(expected.encode(), fields.get("md5sig", "").upper().encode())


def _reported_amount(fields: dict[str, str]) -> tuple[Decimal | None, str]:
    """What the buyer was charged, in the order's terms: the amount and the
    currency the form posted, which Skrill reports back beside what reached
    the merchant's account (mb_amount, mb_currency - the same pair unless
    the account is kept in another currency)."""
    name = "" if fields.get("amount") and fields.get("currency") else "mb_"
    try:
        value = Decimal(fields.get(name + "amount", "").strip())
    except InvalidOperation:
        value = None
    return value if value is not None and value.is_finite() else None, fields.get(name + "currency", "").upper()


def read(fields: dict[str, str], *, later: bool = False) -> Report:
    """What a status report says, once its signature is Skrill's; `later`:
    it came to rec_status_url, about a subscription's later payment."""
    merchant_id, secret_word = settings.SKRILL_MERCHANT_ID, settings.SKRILL_SECRET_WORD
    if not merchant_id or not secret_word or not verify_status(fields, merchant_id, secret_word):
        raise BadSignature("the report is not Skrill's")
    amount, currency = _reported_amount(fields)
    return Report((_LATER if later else _FIRST).get(fields.get("status", ""), Report.PENDING), SkrillProvider.key,
                  reference=fields.get("transaction_id", ""), payment=fields.get("mb_transaction_id", ""), amount=amount, currency=currency,
                  recurring=fields.get("rec_payment_id", ""), payer_email=fields.get("pay_from_email", ""),
                  reason=fields.get("failed_reason_code", ""))


# ----- the Automated Payments Interface -----

ApiCall = Callable[[str, dict[str, str]], str]   # POST url with form fields, the body back


def http_api_call(url: str, fields: dict[str, str]) -> str:
    data = urllib.parse.urlencode(fields).encode()
    with urllib.request.urlopen(url, data=data, timeout=30) as r:   # noqa: S310 - Skrill's own https URL
        return r.read().decode("utf-8", "replace")


# The transport of the store's own requests to Skrill; the tests put a fake here.
api_call: ApiCall = http_api_call


class SkrillApiError(ProviderError):
    pass


def parse_response(text: str) -> dict[str, str]:
    """The fields of an API answer (<response><sid>..</sid></response>);
    SkrillApiError for an <error> answer or something that is not XML."""
    try:
        root = ET.fromstring(text)
    except ET.ParseError as e:
        raise SkrillApiError(f"Skrill's answer is not XML: {text[:200]!r}") from e
    error = root.find("error")
    if error is not None:
        message = (error.findtext("error_msg") or "").strip() or ET.tostring(error, encoding="unicode")
        raise SkrillApiError(f"Skrill refused: {message}")
    return {child.tag: (child.text or "").strip() for child in root}


class SkrillApi:
    """The store's requests to Skrill, signed with the API password."""

    def __init__(self, base_url: str, email: str, api_password: str, call: ApiCall | None = None) -> None:
        self.base_url = base_url.rstrip("/")
        self.email = email
        self.configured = bool(email and api_password)
        self.password_md5 = hashlib.md5(api_password.encode()).hexdigest()   # noqa: S324 - Skrill's scheme
        self.transport = call or api_call

    def call(self, url: str, fields: dict[str, str]) -> str:
        try:
            return self.transport(url, fields)
        except (OSError, http.client.HTTPException) as error:
            raise SkrillApiError(f"Skrill did not answer: {error}") from error

    def refund(self, skrill_transaction: str, *, amount: str = "", note: str = "") -> dict[str, str]:
        """Refund a processed payment, whole or `amount` of it: prepared,
        then executed with the session id; the answer's status is 2 when
        the money went back."""
        fields = {"action": "prepare", "email": self.email, "password": self.password_md5, "mb_transaction_id": skrill_transaction}
        if amount:
            fields["amount"] = amount
        if note:
            fields["refund_note"] = note[:250]
        prepared = parse_response(self.call(f"{self.base_url}/refund.pl", fields))
        sid = prepared.get("sid", "")
        if not sid:
            raise SkrillApiError("Skrill's refund preparation gave no session id")
        done = parse_response(self.call(f"{self.base_url}/refund.pl", {"action": "refund", "sid": sid}))
        if done.get("status", "") != STATUS_PROCESSED:
            raise SkrillApiError(f"Skrill did not process the refund (status {done.get('status', '?')}" +
                                 (f", {done['error']}" if done.get("error") else "") + ")")
        return done

    def send_money(self, *, to_email: str, amount: str, currency: str, subject: str, note: str = "", reference: str = "") -> dict[str, str]:
        """Pay somebody from the store's Skrill account (the Automated
        Payments Interface's send money, pay.pl): prepared, then transferred
        with the session id. `reference` (frn_trn_id) is the store's own id
        of the transfer, so the same payout is never paid twice by Skrill.
        The answer names Skrill's transaction id and its status, 2 when the
        money went."""
        fields = {"action": "prepare", "email": self.email, "password": self.password_md5, "amount": amount, "currency": currency,
                  "bnf_email": to_email, "subject": subject[:250], "note": (note or subject)[:250]}
        if reference:
            fields["frn_trn_id"] = reference[:100]
        prepared = parse_response(self.call(f"{self.base_url}/pay.pl", fields))
        sid = prepared.get("sid", "")
        if not sid:
            raise SkrillApiError("Skrill's transfer preparation gave no session id")
        text = self.call(f"{self.base_url}/pay.pl", {"action": "transfer", "sid": sid})
        done = parse_response(text)
        transaction = {}
        try:   # the transfer's answer nests the transaction: <response><transaction><id>..</id><status>..</status>...
            root = ET.fromstring(text)
            node = root.find("transaction")
            transaction = {child.tag: (child.text or "").strip() for child in node} if node is not None else {}
        except ET.ParseError:
            pass
        status = transaction.get("status", done.get("status", ""))
        if status != STATUS_PROCESSED:
            raise SkrillApiError(f"Skrill did not process the transfer (status {status or '?'}" +
                                 (f", {transaction.get('status_msg')}" if transaction.get("status_msg") else "") + ")")
        return {**done, **transaction}

    def cancel_recurring(self, rec_payment_id: str) -> dict[str, str]:
        """End a recurring payment: Skrill charges the buyer no more."""
        fields = {"action": "cancel_rec_payment", "email": self.email, "password": self.password_md5, "rec_payment_id": rec_payment_id}
        return parse_response(self.call(f"{self.base_url}/query.pl", fields))


def api() -> SkrillApi:
    """The store's Skrill account."""
    return SkrillApi(settings.SKRILL_API_URL, settings.SKRILL_PAY_TO_EMAIL, settings.SKRILL_API_PASSWORD)


# ----- the provider -----

class SkrillProvider(Provider):
    key = "skrill"
    name = "Skrill"
    takes = "Skrill takes cards and the local payment methods of your country."
    needs = ("SKRILL_PAY_TO_EMAIL", "SKRILL_SECRET_WORD", "SKRILL_MERCHANT_ID")

    def _api(self, what: str) -> SkrillApi:
        found = api()
        if not found.configured:
            raise NotConfigured(f"The Skrill API password is not configured: {what}")
        return found

    def hand_off(self, purchase: Purchase) -> HandOff:
        return HandOff(settings.SKRILL_PAY_URL, checkout_fields(purchase, pay_to_email=settings.SKRILL_PAY_TO_EMAIL, base_url=settings.BASE_URL,
                                                                rec_grace_days=settings.GRACE_DAYS))

    def refund(self, payment: str, *, amount: Decimal, currency: str, whole: bool, reference: str, note: str = "", once: str = "") -> str:
        done = self._api("refunds cannot be made here").refund(payment, amount="" if whole else f"{amount:.2f}", note=note)
        return done.get("mb_transaction_id", "")

    def end_recurring(self, recurring: str) -> None:
        self._api("the subscription cannot be cancelled here").cancel_recurring(recurring)

    def problems(self) -> list[str]:
        return [] if api().configured else ["no API password (ULTRASTORE_PORTAL_SKRILL_API_PASSWORD): no refund and no end of a subscription from here"]
