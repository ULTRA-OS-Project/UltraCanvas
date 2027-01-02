"""The audit log on the desk: who did what, when. Nothing is changed here."""

from __future__ import annotations

import json

from django.db.models import Q

from ..store.models import AuditEntry
from .sheets import Kind, Label, Listing, Row, Sheet, facts, kind

# What belongs together under one filter: how the actions' names begin.
PARTS = (("", Label("Everything"), ()),
         ("people", Label("People"), ("account.", "person.", "staff.", "recovery_key.", "terms.", "oidc.")),
         ("money", Label("Money"), ("order.", "payout.", "tax.", "affiliate.payout")),
         ("store", Label("Store"), ("app.", "publisher.", "release.", "product.", "package.", "catalog.", "review.", "report.")),
         ("programmes", Label("Programmes"), ("affiliate.", "promote.", "advertiser.")),
         ("storage", Label("Cloud storage"), ("storage.",)),
         ("verify", Label("Checks"), ("verify.",)),
         ("news", Label("News"), ("news.",)))


def _said(detail) -> str:
    if not detail:
        return ""
    return ", ".join(f"{key}: {value if isinstance(value, str) else json.dumps(value, ensure_ascii=False)}" for key, value in detail.items()) if isinstance(detail, dict) else str(detail)


@kind
class AuditKind(Kind):
    kind, area, name = "audit", "audit", Label("Audit log")
    filters = tuple((key, label) for key, label, _ in PARTS)
    searches = True

    def listing(self, user, state, words_, offset, limit):
        found, begins = AuditEntry.objects.order_by("-pk"), next(starts for key, _, starts in PARTS if key == state)
        if begins:
            wanted = Q()
            for start in begins:
                wanted |= Q(action__startswith=start)
            found = found.filter(wanted)
        if words_:
            found = found.filter(Q(actor_name__icontains=words_) | Q(action__istartswith=words_) | Q(target__iexact=words_))
        return Listing([Row(str(e.pk), e.action, [e.actor_name, f"{e.target_kind} {e.target}".strip(), e.created]) for e in found[offset:offset + limit]], found.count())

    def find(self, pk):
        return AuditEntry.objects.filter(pk=pk).first() if pk.isdecimal() and len(pk) < 19 else None

    def sheet(self, user, e):
        detail = e.detail if isinstance(e.detail, dict) else {}
        said = [(key, value if isinstance(value, str) else json.dumps(value, ensure_ascii=False)) for key, value in detail.items()]
        # The detail's names are the program's own, and stay as they are.
        rest = {"type": "facts", "title": str(Label("Detail")), "rows": [{"name": "", "key": key, "text": value} for key, value in said]} if said else None
        return Sheet(e.action, _said(e.detail)[:200] if not said else "", [], [
            facts("", (Label("When"), e.created), (Label("Who"), e.actor_name), (Label("On what"), f"{e.target_kind} {e.target}".strip())), rest])
