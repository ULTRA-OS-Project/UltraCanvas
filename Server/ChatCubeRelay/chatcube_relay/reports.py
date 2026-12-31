"""What a user can report to the operator of the relay (relay 1.18).

The relay reads none of the messages it carries, so a report brings what it is
about: the ID or the group, why - one of REASONS, the rules a ChatCube shows
before an ID is made -, a few words, and the text of the messages the reporter
chose to show. Pictures and files are never part of one: the relay has no use
for them, and for some of them having a copy would be a crime. What the
messages say is the reporter's word; the relay cannot check it."""

from __future__ import annotations

import secrets

# The reasons, by the name a client sends. ChatCube words them in the user's
# language (Apps/ChatCube/ui/ChatCubeRules.cpp); these are the operator's.
REASONS: dict[str, str] = {
    "child-abuse": "Sexual abuse or exploitation of children",
    "violence": "Violence, threats, or calls for violence",
    "hate": "Racism or hatred",
    "drugs-weapons": "Drugs, weapons or other forbidden goods",
    "terrorism": "Terrorism or other serious crime",
    "harassment": "Harassment, stalking or blackmail",
    "intimate": "Intimate or private material without consent",
    "fraud": "Fraud, spam, or pretending to be somebody else",
    "other": "Something else",
}

# What needs the operator at once, in the order they are listed.
URGENT = {"child-abuse", "terrorism", "violence"}

MAX_MESSAGES = 20
MAX_TEXT = 4000
MAX_NOTE = 1000


def new_report_id() -> str:
    """Short enough to be read out: "R-7K2M9QXW"."""
    alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"
    return "R-" + "".join(secrets.choice(alphabet) for _ in range(8))
