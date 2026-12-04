"""The fixed lists of the feedback board: the kinds of item, the statuses
each goes through, and what the service starts with - the product list
(products.json, which the UltraFeedback application is built with as its
offline copy) and the standard replies (their other languages in
reply_texts.json).

Version: 0.1.0
"""

from __future__ import annotations

import json
from importlib import resources

KINDS = ("error", "feature", "proposal", "inquiry")
# What an item can be, per kind, in the order a person meets them.
STATUSES: dict[str, tuple[str, ...]] = {
    "error": ("new", "accepted", "clarifying", "confirmed", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "feature": ("new", "accepted", "clarifying", "under_review", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "proposal": ("new", "accepted", "clarifying", "under_review", "planned", "in_progress", "shipped", "declined", "forwarded", "duplicate"),
    "inquiry": ("new", "clarifying", "quoted", "accepted", "in_work", "delivered", "declined", "forwarded"),
}
# What the people read for them: accepted "Accepted", clarifying
# "Questioned" (the team asked the sender something), confirmed "Verified",
# declined "Rejected", forwarded "Forwarded to email" (the conversation goes
# on by email with whoever is in charge).
ROADMAP_STATUSES = ("planned", "in_progress", "shipped")
CLOSED_STATUSES = ("shipped", "declined", "duplicate", "delivered")
PRIORITIES = ("", "low", "normal", "high", "urgent")
PRODUCT_KINDS = ("app", "library")
OTHER_PRODUCT = "other"
# The fields of a form only the author and the team read, whatever the
# item's visibility: what the machine reported about itself, a log, how to
# reach the person, what they would pay.
PRIVATE_FIELDS = frozenset({"system", "output", "contact", "budget"})
MAX_FIELDS = 24
MAX_FIELD_CHARS = 20000
# An operator's roles (operator_session.py): these write, an auditor reads.
WRITING_ROLES = ("admin", "support", "reviewer")
TEAM_NAME = "The ULTRA OS team"

# The standard replies the service starts with: a text the team sends with
# one click, and the status the item takes with it. `kinds` empty: every
# kind. {name} is the sender's name, {title} the item's, {product} what it is
# about. `body` is the English text; `texts` the same in other languages, by
# language tag - the team's app fills in the one in the sender's language.
# The team changes, adds and removes them in UltraFeedback Admin.
SEED_REPLIES: tuple[dict, ...] = (
    {"id": "accepted", "title": "Accepted", "status": "accepted", "kinds": [],
     "body": "Thanks for your feedback entry. We have accepted it and will look into it."},
    {"id": "bug-verified", "title": "Bug verified", "status": "confirmed", "kinds": ["error"],
     "body": "Thanks for your feedback entry. We could reproduce the problem and will inform you when the bug is fixed."},
    {"id": "feature-considered", "title": "Feature will be considered", "status": "under_review", "kinds": ["feature"],
     "body": "Thanks for your feedback entry. We will consider your feature request to be implemented in the near future."},
    {"id": "proposal-considered", "title": "Proposal will be considered", "status": "under_review", "kinds": ["proposal"],
     "body": "Thanks for your proposal. We will consider it when we plan the next apps and services, and tell you what we decide."},
    {"id": "question", "title": "Question to the sender", "status": "clarifying", "kinds": [],
     "body": "Thanks for your feedback entry. To go on with it we need a little more from you: "},
    {"id": "forwarded", "title": "Forwarded to email", "status": "forwarded", "kinds": [],
     "body": "Thanks for your feedback entry. We have forwarded it to the colleagues in charge, who will answer you by email."},
    {"id": "rejected", "title": "Rejected", "status": "declined", "kinds": [],
     "body": "Thanks for your feedback entry. We have looked at it and decided not to follow it up. "},
    {"id": "planned", "title": "Planned", "status": "planned", "kinds": ["error", "feature", "proposal"],
     "body": "Good news: this is now planned. We will inform you when work on it starts."},
    {"id": "in-progress", "title": "Work has started", "status": "in_progress", "kinds": ["error", "feature", "proposal"],
     "body": "We have started working on this. We will inform you when it is released."},
    {"id": "bug-fixed", "title": "Bug fixed", "status": "shipped", "kinds": ["error"],
     "body": "The bug you reported is fixed in the latest release. Thanks for your help - tell us if it still happens."},
    {"id": "feature-shipped", "title": "Feature released", "status": "shipped", "kinds": ["feature", "proposal"],
     "body": "What you asked for is in the latest release. Thanks for the suggestion - tell us how it works for you."},
    {"id": "inquiry-received", "title": "Inquiry received", "status": "accepted", "kinds": ["inquiry"],
     "body": "Thanks for your inquiry. We are looking at the task and will come back to you with an offer."},
)

def _data(name: str):
    return json.loads(resources.files(__package__).joinpath(name).read_text(encoding="utf-8"))


def texts_of(reply_id: str) -> dict[str, str]:
    """A seeded reply in the other languages (reply_texts.json, beside this
    file): the languages the applications are translated into."""
    return dict(_data("reply_texts.json").get(reply_id, {}))


def seed_products() -> list[dict]:
    """The list the service starts with (products.json, beside this file;
    the UltraFeedback app is built with the same file as its offline copy)."""
    return list(_data("products.json")["products"])


def mail_texts() -> dict[str, dict[str, str]]:
    """The frame of the mail that carries the team's answer, by language."""
    return _data("mail_texts.json")
