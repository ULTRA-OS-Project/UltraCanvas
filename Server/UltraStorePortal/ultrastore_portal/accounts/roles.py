"""The operator's roles, and what each may change.

An operator is an account with `is_staff`: it opens the operator's pages,
and every operator reads all of them. What one may *change* is the role's
(`User.operator_role`; an operator with none named is an admin):

| role | may |
|---|---|
| `admin` | everything but what is the verifier's |
| `reviewer` | decide on publishers and releases, choose the editor's picks, publish the catalog, answer the feedback, write ULTRA OS News |
| `support` | handle the reports, suspend and reinstate an app, stop an account's cloud storage, answer the feedback |
| `verifier` | decide on UltraVerify's checks, and open what is sealed there |
| `auditor` | read everything, change nothing |

UltraVerify's checks are the verifier's alone (verify/services.py): an admin
does not see a person's name and birthday, or a paper somebody sent in, by
being an admin. A verifier needs the second factor as well (two_factor.py);
without it on, the account decides nothing and opens nothing.

Money - refunds, the tax rates, the payouts, cloud storage's offers, its
hosters' prices and an amount for one account - and the two programmes (the
affiliates' admission and sanctions, advertising's prices and stops) are an
admin's alone. Who is an operator, and in which role, is set in the
admin site, which is a superuser's.

Version: 0.3.0 - the verifier (verify.decide)
Version: 0.2.0 - news.post: writing and publishing ULTRA OS News (admin, reviewer)
Version: 0.1.0
"""

from __future__ import annotations

PERMISSIONS: dict[str, frozenset[str]] = {
    "admin": frozenset({"review.decide", "apps.feature", "publish", "reports.handle", "apps.suspend", "money.manage", "programmes.manage", "feedback.answer", "news.post"}),
    "reviewer": frozenset({"review.decide", "apps.feature", "publish", "feedback.answer", "news.post"}),
    "support": frozenset({"reports.handle", "apps.suspend", "feedback.answer"}),
    "verifier": frozenset({"verify.decide"}),
    "auditor": frozenset(),
}
ROLES = tuple(PERMISSIONS)


def allowed(role: str, permission: str) -> bool:
    return permission in PERMISSIONS.get(role, frozenset())
