"""The operator's roles: which parts each opens, and what it may change there.

An operator is an account with `is_staff` and one or more roles
(`User.operator_roles`). What somebody may do is what any of their roles
says; an account without a role opens nothing. The parts are AREAS: one is
opened for reading by its `<area>.read` permission (UltraVerify's by
`verify.decide`), and what is changed in it has a permission of its own.
The server asks for both, on every page (web/utils.py) and at every call
(api/), so a page that is not in somebody's menu is closed as well.

| role | reads | changes |
|---|---|---|
| `admin` | everything but the verifier's | everything but what is the verifier's |
| `support` | conversations, people, orders, reports, the store | answers, helps an account, refunds up to a limit, handles reports, suspends an app, stops an account's storage |
| `moderator` | conversations, reports, the store | answers, handles reports, suspends an app |
| `reviewer` | conversations, reports, the store, the news | answers, decides on publishers, releases and products, the editor's picks, publishes the catalog, writes the news |
| `programmes` | conversations, the store, the programmes, the figures | answers, affiliates and advertising |
| `finance` | orders, money, the programmes, the audit log, the figures, the plans | refunds, payouts, tax rates, cloud storage's plans, prices and amounts |
| `analyst` | the figures, the plans | nothing |
| `verifier` | UltraVerify's checks | decides on them, and opens what is sealed there |
| `auditor` | everything but the verifier's | nothing |

UltraVerify's checks are the verifier's alone (verify/services.py): an admin
does not open them by being an admin. Who is an operator, and in which
roles, is an admin's to say (`staff.manage`, accounts/staff.py) - of
everybody but themselves.

A refund above SUPPORT_REFUND_LIMIT needs `money.manage` as well
(billing/refunds.py).
"""

from __future__ import annotations

from collections.abc import Iterable

# The parts of the operator's work, as the menu and the Staff page name them.
AREAS: dict[str, str] = {
    "feedback": "Conversations",
    "people": "People",
    "orders": "Orders",
    "reports": "Reports",
    "store": "Store",
    "programmes": "Programmes",
    "verify": "Verification",
    "money": "Money",
    "news": "News",
    "staff": "Staff",
    "audit": "Audit log",
    "figures": "Figures",
    "plans": "Plans and prices",
}

# What is changed, and the areas it is done in: whoever may change something reads it.
CHANGES: dict[str, tuple[str, ...]] = {
    "feedback.answer": ("feedback",),
    "people.help": ("people",),
    "orders.refund": ("orders",),
    "reports.handle": ("reports",),
    "apps.suspend": ("reports", "store"),
    "review.decide": ("store",),
    "apps.feature": ("store",),
    "publish": ("store",),
    "programmes.manage": ("programmes",),
    "money.manage": ("money", "orders", "plans"),
    "news.post": ("news",),
    "staff.manage": ("staff",),
    "verify.decide": ("verify",),
}


def reading(area: str) -> str:
    """The permission an area is opened for reading with."""
    return "verify.decide" if area == "verify" else f"{area}.read"


def _role(reads: str, *changes: str) -> frozenset[str]:
    return frozenset([reading(area) for area in reads.split()] + list(changes))


_ALL = " ".join(area for area in AREAS if area != "verify")

PERMISSIONS: dict[str, frozenset[str]] = {
    "admin": _role(_ALL, *(change for change in CHANGES if change != "verify.decide")),
    "support": _role("feedback people orders reports store news", "feedback.answer", "people.help", "orders.refund", "reports.handle", "apps.suspend"),
    "moderator": _role("feedback reports store news", "feedback.answer", "reports.handle", "apps.suspend"),
    "reviewer": _role("feedback reports store news", "feedback.answer", "review.decide", "apps.feature", "publish", "news.post"),
    "programmes": _role("feedback store programmes news figures", "feedback.answer", "programmes.manage"),
    "finance": _role("orders money programmes audit figures plans", "orders.refund", "money.manage"),
    "analyst": _role("figures plans"),
    "verifier": _role("verify"),
    "auditor": _role(_ALL),
}
ROLES = tuple(PERMISSIONS)

# One line each, for the Staff page.
ABOUT: dict[str, str] = {
    "admin": "Everything but UltraVerify's checks, and who is an operator",
    "support": "Answers people, helps with an account, refunds up to a limit, handles reports",
    "moderator": "Answers people and handles reports",
    "reviewer": "Decides on publishers, releases and products, and writes the news",
    "programmes": "Affiliates and advertising",
    "finance": "Refunds, payouts, tax, and cloud storage's plans and prices",
    "analyst": "Reads the figures and the plans",
    "verifier": "Decides on UltraVerify's checks, and opens what is sealed there",
    "auditor": "Reads everything but UltraVerify's checks, and changes nothing",
}


def permissions_of(roles: Iterable[str]) -> frozenset[str]:
    """What these roles may do together."""
    return frozenset().union(*(PERMISSIONS.get(role, frozenset()) for role in roles))


def allowed(roles: str | Iterable[str], permission: str) -> bool:
    return permission in permissions_of([roles] if isinstance(roles, str) else roles)


def opened(roles: Iterable[str]) -> list[str]:
    """The areas these roles read, in the menu's order."""
    may = permissions_of(roles)
    return [area for area in AREAS if reading(area) in may]


def named(roles: Iterable[str]) -> list[str]:
    """Roles as they are kept: the known ones, each once, in their order."""
    given = set(roles)
    return [role for role in ROLES if role in given]
