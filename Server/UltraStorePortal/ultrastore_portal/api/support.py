"""Helping people, for the team's application UltraAdminSupport
(Apps/UltraAdminSupport), under <root>/v1/support/. What may be done, and
from what, is decided in accounts/support.py, billing/refunds.py and
accounts/factor_removal.py; the conversations themselves are the feedback
service's (api/feedback.py, /feedback/v1/admin/items?kind=support).

  POST search {q}                     exactly this address, order, receipt, licence, transaction,
                                      report or conversation -> {people, orders, conversations, reports}
  POST people/open {from} [account]   a person's page, written to the audit log
  POST people/{id}/sign-out {from}    out of every browser, application and service
  POST people/{id}/storage {from, do: stop|allow|amount|no_amount, why, gigabytes?, until?}
  POST people/{id}/factor {from, code}
                                      a lost second factor: asked for
  GET  factors                        what waits for a second operator, and for the person
  POST factors/{id}/confirm {code}    by another operator: 72 hours from now it is off
  POST factors/{id}/stop {why}

  GET  orders?state=&limit=&offset=   -> {orders, total}
  GET  orders/{id}                    with its payments, what is left to give back and `limit`, what
                                      this operator gives back alone (null: no limit)
  POST orders/{id}/refund {amount?, revoke?, note?, once, code, from?}
                                      -> {state: "made"|"asked", order}; above the limit it is asked for
  POST orders/{id}/end-recurring
  GET  refunds                        what was asked for and waits
  POST refunds/{id}/decide {make, answer?, code}
  POST refunds/{id}/withdraw

  GET  reports?state=open|resolved|dismissed&limit=&offset=
  GET  reports/{id}                   with what it is about
  POST reports/{id}/decide {action: resolve|dismiss, findings?, outcome}
  POST apps/{app id}/suspend {reason}, apps/{app id}/reinstate
  POST reviews/{id}/remove {reason}, reviews/{id}/restore
  POST shared/stop {word, because}, shared/allow {word}

`from` is {kind: "conversation"|"order"|"report"|"reason", id?, reason?}.
The bearer is an operator's session (POST <root>/v1/operators/signin); each
call asks for its area and for what the change needs (accounts/roles.py).
Searching and opening are POST, though they change nothing: an address does
not belong in a web server's log. What cannot be undone - a refund, a
second factor taken off - asks for the operator's own second factor again
(`code`, 401 two_factor_required).

Errors are {"error", "error_description"} with a 4xx status.
"""

from __future__ import annotations

from django.conf import settings
from django.http.response import HttpResponseBase

from ..accounts import factor_removal, operators, staff, support
from ..billing import refunds
from ..billing import services as billing
from ..billing.models import Order
from ..feedback.services import iso
from ..reviews import services as reviews
from ..reviews.models import AppReview
from ..storage import accounts as storage_accounts
from ..storage import services as storage
from ..storage import sharing
from ..store import services as store
from ..store.models import App, AuditEntry, Publisher, Report
from ..web.utils import client_address
from .feedback import Refused, bearer, body_of, optional_flag, optional_text, page, refusal, route, text

__all__ = ["route", "search", "person_open", "person_sign_out", "person_storage", "person_factor", "factors", "factor_confirm", "factor_stop", "orders", "order",
           "order_refund", "order_end_recurring", "refund_requests", "refund_decide", "refund_withdraw", "reports", "report", "report_decide", "app_action",
           "review_action", "shared_action"]


def _who(request, *areas: str, to: str = ""):
    """The operator who asks: with one of the areas open, and with what the
    change needs."""
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    if areas and not operators.opens(user, *areas):
        raise Refused(403, "forbidden", f"The role {user.role} does not open this")
    if to and not user.may(to):
        raise Refused(403, "forbidden", f"The role {user.role} reads this and does not change it")
    return user


def _do(change, *args, **named):
    """Something of the portal's own, its refusal as this service's."""
    try:
        return change(*args, **named)
    except support.Refused as refused:
        raise Refused(refused.status, refused.code, str(refused)) from None
    except billing.BillingError as refused:
        raise Refused(refused.status, refused.code, refused.description) from None
    except (factor_removal.Refused, staff.Refused, storage.Refused, store.Refused, reviews.Refused) as refused:
        raise Refused(400, "invalid", str(refused)) from None


def _again(request, user, body: dict, *, needed: bool = False) -> HttpResponseBase | None:
    """The operator's second factor once more. What it answers is returned,
    not raised: raising takes back what the request wrote, and the count of
    wrong codes with it."""
    try:
        operators.again(user, optional_text(body, "code", 32) or "", client_address(request), needed=needed)
    except operators.Refused as refused:
        return refusal(request, refused.status, refused.code, refused.description)
    return None


def _source(user, body: dict) -> support.Source:
    given = body.get("from") or {}
    if not isinstance(given, dict):
        raise Refused(400, "bad_request", "from is what the page was opened from: {kind, id} or {kind: reason, reason}")
    named = given.get("id", "")
    return _do(support.source_of, user, optional_text(given, "kind", 20) or "", str(named) if isinstance(named, int) else optional_text(given, "id", 64) or "",
               optional_text(given, "reason", 400) or "")


# ------------------------------------------------------------- the people

def search(request):
    user = _who(request, "people", "orders", "reports", "feedback")
    return support.search(user, text(body_of(request), "q", 254, 1))


def person_open(request):
    user, body = _who(request, "people"), body_of(request)
    source = _source(user, body)
    subject = _do(support.person_of, user, source, optional_text(body, "account", 254) or "")
    support.opened(user, source, subject)
    return support.page(user, source, subject)


def _person(request, pk: int, action: str, body: dict):
    """The person something is done to, from a source that allows it."""
    user = _who(request, "people", to=support.ACTIONS[action])
    source = _source(user, body)
    subject = _do(support.person_of, user, source, str(pk))
    _do(support.check, user, source, subject, action)
    return user, source, subject


def person_sign_out(request, pk: int):
    _who(request, "people", to=support.ACTIONS[support.SIGN_OUT])
    user, source, subject = _person(request, pk, support.SIGN_OUT, body_of(request))
    staff.end_everywhere(subject)
    store.audit(user, "account.signed_out", "account", str(subject.pk), **source.said())
    return support.page(user, source, subject)


STORAGE = {   # what is done, what a role must carry, and the change itself
    "stop": (support.STOP, lambda subject, body, why, user: storage_accounts.stop(subject, why, user)),
    "allow": (support.ALLOW, lambda subject, body, why, user: storage_accounts.allow(subject, why, user)),
    "amount": (support.AMOUNT, lambda subject, body, why, user: storage_accounts.set_amount(subject, optional_text(body, "gigabytes", 20) or "", optional_text(body, "until", 10) or "", why, user)),
    "no_amount": (support.AMOUNT, lambda subject, body, why, user: storage_accounts.clear_amount(subject, why, user)),
}


def person_storage(request, pk: int):
    who = _who(request, "people")
    if not any(who.may(support.ACTIONS[action]) for action, _ in STORAGE.values()):
        raise Refused(403, "forbidden", f"The role {who.role} reads this and does not change it")
    body = body_of(request)
    wanted = text(body, "do", 20)
    if wanted not in STORAGE:
        raise Refused(400, "bad_request", "do is one of " + ", ".join(STORAGE))
    action, change = STORAGE[wanted]
    user, source, subject = _person(request, pk, action, body)
    _do(change, subject, body, optional_text(body, "why", 400) or "", user)
    return support.page(user, source, subject)


# ------------------------------------------------------ a lost second factor

def person_factor(request, pk: int):
    _who(request, "people", to=support.ACTIONS[support.FACTOR])
    body = body_of(request)
    user, source, subject = _person(request, pk, support.FACTOR, body)
    wrong = _again(request, user, body, needed=True)
    if wrong is not None:
        return wrong
    _do(factor_removal.start, subject, user, conversation=int(source.ref))
    return support.page(user, source, subject)


def factors(request):
    user = _who(request, "people")
    rows = [*factor_removal.to_confirm(), *factor_removal.running()]
    return {"factors": [{**support.removal_object(row), "email": row.user.email, "yours": row.started_by_id == user.pk} for row in rows]}


def factor_confirm(request, pk: int):
    user = _who(request, "people", to="people.help")
    wrong = _again(request, user, body_of(request), needed=True)
    if wrong is not None:
        return wrong
    return support.removal_object(_do(factor_removal.confirm, pk, user))


def factor_stop(request, pk: int):
    user = _who(request, "people", to="people.help")
    _do(factor_removal.give_up, pk, user, text(body_of(request), "why", 400, 1))
    return {"stopped": True}


# -------------------------------------------------------------- the orders

def _order_or_404(public_id: str) -> Order:
    found = Order.objects.select_related("app__publisher", "buyer").filter(public_id=public_id).first()
    if found is None:
        raise Refused(404, "no_such_order", "There is no such order")
    return found


def _request(row, user) -> dict:
    return {"id": row.pk, "order": row.order.public_id, "name": row.order.app_name, "amount": f"{row.amount:.2f}", "currency": row.currency, "revoke": row.revoke,
            "note": row.note, "asked_by": row.asked_by.display_name if row.asked_by else "", "asked_at": iso(row.asked_at), "conversation": row.conversation or 0,
            "state": row.state, "yours": row.asked_by_id == user.pk}


def _full(row: Order, user) -> dict:
    """An order as the operator's page shows it, and what may be done."""
    limit, waits = refunds.limit_of(user, row), refunds.open_of(row)
    left = billing.refundable(row)[1]
    can = []
    if row.paid_at and left > 0 and (user.may(refunds.ASK) or user.may(refunds.MANAGE)):
        can.append("refund")
    if row.recurring_end_due and (user.may(refunds.ASK) or user.may(refunds.MANAGE)):
        can.append("end_recurring")
    if waits is not None and user.may(refunds.MANAGE) and waits.asked_by_id != user.pk:
        can.append("decide")
    return {
        **support.order_row(row), "publisher": row.app.publisher.name, "publisher_slug": row.app.publisher.slug, "opened": iso(row.created), "source": row.source,
        "provider": row.provider, "transaction": row.provider_transaction, "has_account": row.buyer_id is not None, "licence_id": row.licence_id,
        "subscription": {"state": row.subscription_status, "paid_until": row.paid_until.isoformat() if row.paid_until else "",
                         "valid_until": row.valid_until.isoformat() if row.valid_until else "", "end_due": row.recurring_end_due, "cancelled_at": iso(row.cancelled_at),
                         "cancelled_by": row.get_cancelled_by_display()} if row.cycle else None,
        "revoked_at": iso(row.revoked_at), "revoked_reason": row.revoked_reason, "notes": row.notes,
        "payments": [{"at": iso(p.at), "kind": p.kind, "name": p.get_kind_display(), "amount": str(p.signed_amount), "currency": p.currency, "receipt_no": p.receipt_no or 0,
                      "transaction": p.provider_transaction, "note": p.note} for p in row.payments.all()],
        "left": f"{left:.2f}", "limit": None if limit is None else f"{limit:.2f}", "request": _request(waits, user) if waits is not None else None, "may": can,
        "history": [{"at": iso(entry.created), "by": entry.actor_name, "action": entry.action, "detail": entry.detail}
                    for entry in AuditEntry.objects.filter(target_kind="order", target=row.public_id)[:30]],
    }


def orders(request):
    _who(request, "orders")
    state, (offset, limit) = request.GET.get("state", ""), page(request)
    found = Order.objects.select_related("app").order_by("-pk")
    found = found.filter(status=state) if state in dict(Order.STATES) else found.exclude(status__in=[Order.OPEN, Order.CANCELLED])   # what money moved on
    return {"orders": [support.order_row(row) for row in found[offset:offset + limit]], "total": found.count(), "states": [{"id": key, "name": name} for key, name in Order.STATES]}


def order(request, public_id: str):
    user = _who(request, "orders")
    return _full(_order_or_404(public_id), user)


def _money(request):
    user = _who(request, "orders")
    if not (user.may(refunds.ASK) or user.may(refunds.MANAGE)):
        raise Refused(403, "forbidden", f"The role {user.role} reads this and does not change it")
    return user


def order_refund(request, public_id: str):
    user, body = _money(request), body_of(request)
    found, once = _order_or_404(public_id), text(body, "once", 32, 8)
    source = _source(user, body) if body.get("from") else None
    _do(support.check_order, source, found)
    wrong = _again(request, user, body)
    if wrong is not None:
        return wrong
    asked = _do(refunds.refund, found, user, amount=optional_text(body, "amount", 12) or "", revoke=optional_flag(body, "revoke"), note=optional_text(body, "note", 300) or "",
                once=once, conversation=int(source.ref) if source is not None and source.kind == support.CONVERSATION else None)
    return {"state": "made" if asked is None else "asked", "order": _full(_order_or_404(public_id), user)}


def order_end_recurring(request, public_id: str):
    user = _money(request)
    _do(billing.end_due, user, order=_order_or_404(public_id))
    return _full(_order_or_404(public_id), user)


def refund_requests(request):
    user = _who(request, "orders")
    return {"requests": [_request(row, user) for row in refunds.waiting()]}


def refund_decide(request, pk: int):
    user, body = _who(request, "orders", to=refunds.MANAGE), body_of(request)
    make = optional_flag(body, "make")
    if make is None:
        raise Refused(400, "bad_request", "make is true, or false for declining it")
    wrong = _again(request, user, body) if make else None
    if wrong is not None:
        return wrong
    row = _do(refunds.decide, pk, user, make=make, answer=optional_text(body, "answer", 300) or "")
    return _full(_order_or_404(row.order.public_id), user)


def refund_withdraw(request, pk: int):
    user = _money(request)
    row = _do(refunds.withdraw, pk, user)
    return _full(_order_or_404(row.order.public_id), user)


# ------------------------------------------------------------- the reports

def _report_row(row: Report) -> dict:
    return {"id": row.pk, "about": row.target_kind, "about_name": row.get_target_kind_display(), "target": row.target, "kind": row.kind, "text": row.text[:200],
            "state": row.state, "state_name": row.get_state_display(), "at": iso(row.created)}


def _app(row: App, user) -> dict:
    return {"id": row.app_id, "name": row.name, "publisher": row.publisher.name, "suspended": row.suspended, "suspend_reason": row.suspend_reason,
            "url": settings.BASE_URL + row.get_absolute_url(), "may": ["reinstate" if row.suspended else "suspend"] if user.may("apps.suspend") else []}


def _review(row: AppReview, user) -> dict:
    return {"id": row.pk, "app": row.app.app_id, "app_name": row.app.name, "by": row.name, "rating": row.rating, "title": row.title, "text": row.text, "at": iso(row.written),
            "removed_at": iso(row.removed_at), "removed_reason": row.removed_reason, "may": ["restore" if row.removed_at else "remove"] if user.may("reports.handle") else []}


def _report(row: Report, user) -> dict:
    """A report, and what it is about as it stands today."""
    app = App.objects.select_related("publisher").filter(app_id=row.target).first()
    review = reviews.named(row.target) if row.target_kind == "review" else None
    publisher = Publisher.objects.filter(slug=row.target).first() if row.target_kind == "merchant" else None
    return {**_report_row(row), "text": row.text, "reporter": row.reporter, "findings": row.findings, "outcome": row.outcome,
            "handled_by": row.handled_by.display_name if row.handled_by else "", "handled_at": iso(row.handled_at),
            "app": _app(app, user) if app is not None else None, "review": _review(review, user) if review is not None else None,
            "publisher": {"slug": publisher.slug, "name": publisher.name, "state": publisher.state} if publisher is not None else None,
            "may": ["decide"] if row.state == Report.OPEN and user.may("reports.handle") else []}


def _report_or_404(pk: int) -> Report:
    found = Report.objects.select_related("handled_by").filter(pk=pk).first()
    if found is None:
        raise Refused(404, "no_such_report", "There is no such report")
    return found


def reports(request):
    _who(request, "reports")
    state, (offset, limit) = request.GET.get("state", ""), page(request)
    found = Report.objects.filter(state=state) if state in dict(Report.STATES) else Report.objects.all()
    found = found.order_by("created", "pk") if state == Report.OPEN else found.order_by("-created", "-pk")   # what waits: the longest first
    return {"reports": [_report_row(row) for row in found[offset:offset + limit]], "total": found.count()}


def report(request, pk: int):
    user = _who(request, "reports")
    return _report(_report_or_404(pk), user)


def report_decide(request, pk: int):
    user, body = _who(request, "reports", to="reports.handle"), body_of(request)
    found = _report_or_404(pk)
    if found.state != Report.OPEN:
        raise Refused(409, "decided_already", "This report was closed meanwhile")
    _do(store.handle_report, found, user, text(body, "action", 10), optional_text(body, "findings", 8000) or "", text(body, "outcome", 300, 1))
    return _report(_report_or_404(pk), user)


def app_action(request, app_id: str, action: str):
    user, body = _who(request, "store", "reports", to="apps.suspend"), body_of(request)
    found = App.objects.select_related("publisher").filter(app_id=app_id).first()
    if action not in ("suspend", "reinstate"):
        raise Refused(404, "not_found", "An app is suspended or reinstated here")
    if found is None:
        raise Refused(404, "no_such_app", "There is no such app")
    _do(store.set_app_suspended, found, user, action == "suspend", optional_text(body, "reason", 2000) or "")
    return _app(found, user)


def review_action(request, pk: int, action: str):
    user, body = _who(request, "reports", to="reports.handle"), body_of(request)
    found = AppReview.objects.select_related("app__publisher", "author").filter(pk=pk).first()
    if action not in ("remove", "restore"):
        raise Refused(404, "not_found", "A review is removed or restored here")
    if found is None:
        raise Refused(404, "no_such_review", "There is no such review")
    if action == "remove":
        _do(reviews.remove, found, user, optional_text(body, "reason", 300) or "")
    else:
        _do(reviews.restore, found, user)
    return _review(found, user)


def shared_action(request, action: str):
    """A file that was reported: nobody fetches it any more, or again. Whose
    it is, and what it is called, is not answered."""
    user, body = _who(request, "reports", to="reports.handle"), body_of(request)
    if action not in ("stop", "allow"):
        raise Refused(404, "not_found", "A shared file is stopped or allowed here")
    word = text(body, "word", 400, 1)
    found = _do(sharing.stop, word, optional_text(body, "because", 200) or "", user) if action == "stop" else _do(sharing.allow, word, user)
    return {"stopped": iso(found.stopped), "because": found.because, "fetched": found.fetched}
