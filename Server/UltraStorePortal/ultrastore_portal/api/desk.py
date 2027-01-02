"""The desk: what the team decides beside people's questions - publishers,
releases and products, affiliates and ads, payouts and tax, UltraVerify's
checks - and the audit log, for the team's application UltraAdminSupport,
under <root>/v1/desk/. What a page holds and what may be done there is
described by the portal (desk/sheets.py); the application draws it.

  GET  kinds                          what this operator opens: {kinds: [{kind, area, name, lists}]}
  GET  {kind}?state=&q=&offset=&limit=
                                      a list: {kind, area, name, filters, filter, searches, rows: [{id, title, line, badges}],
                                      total, blocks, acts}
  POST {kind} {do, fields, code?}     something done from the list -> {said, shown, letter}
  GET  {kind}/{id}                    one of them: {kind, id, area, title, about, badges, blocks, acts, version, page}
  POST {kind}/{id} {do, fields, version, code?}
                                      -> {said, shown, letter}: `shown` are blocks for this one time - a sealed
                                      name that was opened - and `letter` is one to print, or null: its code is
                                      never shown again. What the page holds now is asked for again: a page that
                                      cannot be made does not take back what was done
  GET  {kind}/{id}/files/{name}       a file for this operator's eyes: a build to try
  POST {kind}/{id}/files/{name}       one whose opening is written to the audit log: a sealed paper

An act is {do, name, intro, tone, code, fields: [{name, label, kind, required,
value, hint, options}]}; the kinds of a field are line, lines, amount,
choice, tick, day and time. What is done is asked for again here: an act
this operator is not offered, for this subject, as it is now, is refused
(409 not_offered). `version` is the one of the sheet that was looked at;
where a publisher may have changed something since, the decision is refused.
`code`: the operator's second factor again, where the act says so.

Every cell of a row is {text}, {label} (words of the portal's own, which the
application has in its languages), {at} (a moment, or a day alone),
{amount, currency} or {link}, or {parts: [cells]} to be read one after the
other, and may carry {open: {kind, id}}.

The bearer is an operator's session (POST <root>/v1/operators/signin).
Errors are {"error", "error_description"} with a 4xx status.
"""

from __future__ import annotations

from django.http import HttpResponseBase

from .. import desk
from ..accounts import operators
from ..desk import sheets
from ..web.utils import client_address
from .feedback import Refused, bearer, body_of, optional_text, page, route, text

__all__ = ["route", "kinds", "listing", "do_listed", "sheet", "do", "file"]


def _operator(request):
    user = operators.operator_of(bearer(request))
    if user is None:
        raise Refused(401, "unauthorized", "The session is over: sign in again")
    return user


def _kind(request, name: str) -> tuple:
    user, of = _operator(request), desk.KINDS.get(name)
    if of is None or not of.on():
        raise Refused(404, "no_such_kind", "There is no such page on this portal")
    if not operators.opens(user, *of.areas):
        raise Refused(403, "forbidden", f"The role {user.role} does not open this")
    return user, of


def _subject(of, pk: str):
    subject = None if "\0" in pk else of.find(pk)     # PostgreSQL takes no text with one in it
    if subject is None:
        raise Refused(404, "not_found", "There is no such entry, or it is gone")
    return subject


def _again(request, user, body: dict) -> None:
    try:
        operators.again(user, optional_text(body, "code", 32) or "", client_address(request))
    except operators.Refused as refused:
        raise Refused(refused.status, refused.code, refused.description) from None


def _done(call, *args):
    """Something of the portal's own; its refusals as this service's."""
    try:
        return call(*args)
    except sheets.Refused as refused:
        raise Refused(refused.status, refused.code, str(refused)) from None
    except desk.REFUSALS as refused:
        raise Refused(getattr(refused, "status", 400), "invalid", getattr(refused, "description", "") or str(refused)) from None


def _perform(request, user, of, subject) -> dict:
    body = body_of(request)
    wanted = text(body, "do", 40)
    act = next((act for act in sheets.offered(of, user, subject) if act.do == wanted), None)
    if act is None:
        raise Refused(409, "not_offered", "This cannot be done here now. Somebody may have decided meanwhile, or your role reads this and does not change it")
    values = _done(sheets.read, act, body.get("fields"))
    if act.again:
        _again(request, user, body)
    said = _done(act.run, sheets.Asked(user, subject, values, optional_text(body, "version", 100) or "", client_address(request)))
    done = said if isinstance(said, sheets.Done) else sheets.Done(said or sheets.Label("Saved."))
    return {"said": sheets.cell(done.said), "shown": list(done.shown), "letter": done.letter}


def kinds(request):
    user = _operator(request)
    return {"kinds": [{"kind": of.kind, "area": next(area for area in of.areas if operators.opens(user, area)), "name": str(of.name), "lists": type(of).listing is not sheets.Kind.listing}
                      for of in desk.KINDS.values() if of.on() and operators.opens(user, *of.areas)]}


def _listed(request, user, of) -> dict:
    if type(of).listing is sheets.Kind.listing:
        raise Refused(404, "no_list", "These are opened from somewhere else")
    offset, limit = page(request)
    return sheets.describe_list(of, user, request.GET.get("state"), request.GET.get("q", "").replace("\0", "").strip()[:100], offset, limit)


def listing(request, kind: str):
    user, of = _kind(request, kind)
    return _listed(request, user, of)


def do_listed(request, kind: str):
    user, of = _kind(request, kind)
    return _perform(request, user, of, None)


def sheet(request, kind: str, pk: str):
    user, of = _kind(request, kind)
    return sheets.describe(of, user, _subject(of, pk), pk)


def do(request, kind: str, pk: str):
    user, of = _kind(request, kind)
    return _perform(request, user, of, _subject(of, pk))


def file(request, kind: str, pk: str, name: str) -> HttpResponseBase:
    """The bytes, and never kept on the way."""
    user, of = _kind(request, kind)
    found = _done(of.file, user, _subject(of, pk), name, request.method == "POST") if hasattr(of, "file") else None
    if found is None:
        raise Refused(404, "no_such_file", "There is no such file here")
    found["Cache-Control"] = "no-store"
    return found
