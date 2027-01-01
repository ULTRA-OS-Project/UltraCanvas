"""The team's applications signing an operator in, under <root>/v1/operators/
(accounts/operators.py) - what UltraFeedback Admin asks before it speaks to
the feedback service (Apps/UltraFeedback/core/FeedbackClient.cpp,
AdminClient::SignIn).

  POST /v1/operators/signin    {email, password, totp?, recovery_code?} -> {token, hours, operator}
                               401 bad_credentials; 403 forbidden (not an operator's account);
                               401 two_factor_required (the account has a second factor, and the
                               code is missing or wrong); 429 too_many
  POST /v1/operators/signout   Authorization: Bearer <token> -> {signed_out}
  GET  /v1/operators/me        Authorization: Bearer <token> -> the operator
  GET  /v1/operators/waiting   Authorization: Bearer <token> -> what waits for a decision (waiting.py):
                               {count, url, groups: [{kind, name, count, oldest, yours, url, items: [{id, title, by,
                               since, url}]}], notices: [{kind, text, url}]} - ads, apps, products, publishers,
                               affiliates, reports; `yours`: this operator's role may decide on it

An operator is {id, email, name, role, permissions, two_factor}. The token
is the bearer of the team's calls from then on (the feedback service's
/v1/admin/...). The second factor is set up on the account's own page, in
a browser.

Errors are {"error", "error_description"} with a 4xx status.

Version: 0.3.0 - GET /v1/operators/waiting
Version: 0.2.0 - waiting
Version: 0.1.0
"""

from __future__ import annotations

from django.conf import settings

from .. import waiting as queue
from ..accounts import operators, shield
from ..web.utils import client_address
from .feedback import Refused, bearer, body_of, optional_text, refusal, route, text

__all__ = ["route", "signin", "signout", "me", "waiting"]


def signin(request):
    body = body_of(request)
    email, password = text(body, "email", 254, 3), text(body, "password", 1024, 1)
    code = optional_text(body, "totp", 16) or optional_text(body, "recovery_code", 32) or ""
    # Ten tries a quarter of an hour for a network at one account, as at the
    # sign-in page, counted in the database (accounts/shield.py).
    # Answered, not raised, here and below: raising would take the count of
    # this try back with everything else the request wrote.
    if shield.tries("operator-signin", email.strip().lower(), client_address(request), 10, shield.QUARTER):
        return refusal(request, 429, "too_many", "Too many attempts. Wait fifteen minutes and try again")
    try:
        token, user = operators.sign_in(request, email, password, code)
    except operators.Refused as refused:
        return refusal(request, refused.status, refused.code, refused.description)
    return {"token": token, "hours": settings.OPERATOR_SESSION_HOURS, "operator": operators.describe(user)}


def _operator(request):
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    return user


def signout(request):
    return {"signed_out": operators.sign_out(bearer(request))}


def me(request):
    return operators.describe(_operator(request))


def waiting(request):
    return queue.describe(_operator(request))
