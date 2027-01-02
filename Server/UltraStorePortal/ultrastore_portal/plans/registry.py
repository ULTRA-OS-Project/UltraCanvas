"""What a plan is a plan of, and what it may allow.

A **product** is one of our services that is sold by subscription. An account
has one plan of each at a time. An **entitlement** is a name and a value that
says what somebody with the plan may do: the service behind the product goes
by it, and an application asks for it - never for the plan's name or price,
so that the operator can cut the plans anew without a new release of either.

A new product, or a new thing a plan can allow, is an entry here and the
service that holds itself to it. A new plan is a row (/operator/plans/).

Cloud storage is a product as well, with offers of its own (storage/): a size
is what one of them is, and the files, the limit and UltraCloud Admin are
built on that. services.catalogue lists it with the others.
"""

from __future__ import annotations

from dataclasses import dataclass

ALWAYS, NUMBER, CHOICES = "always", "number", "choices"
MAX_NUMBER = 10 ** 12


class Wrong(ValueError):
    """What a plan was to allow makes no sense; the message is for the operator."""


@dataclass(frozen=True)
class Entitlement:
    kind: str                                  # ALWAYS: true in every plan of the product; NUMBER: a whole number from 1; CHOICES: one or more of `choices`
    label: str                                 # as the operator reads it
    says: str = ""                             # what a buyer reads, with the value for {}; nothing without it
    help: str = ""
    choices: tuple[tuple[str, str], ...] = ()
    told: bool = True                          # whether the public list of plans carries it (/v1/plans)

    def clean(self, value):
        """The value as it is kept, from a form or from a program."""
        if self.kind == ALWAYS:
            return True
        if self.kind == CHOICES:
            given = value if isinstance(value, (list, tuple)) else []
            if not given or not all(word in dict(self.choices) for word in given):
                raise Wrong(f"{self.label}: choose at least one of {', '.join(label for _, label in self.choices)}.")
            return [word for word, _ in self.choices if word in given]   # each once, in the order they have here
        text = str(value if value is not None else "").strip()
        if isinstance(value, bool) or not (text.isascii() and text.isdecimal()) or not 1 <= int(text) <= MAX_NUMBER:
            raise Wrong(f"{self.label}: a whole number from 1.")
        return int(text)

    def line(self, value) -> str:
        """What a buyer reads of it."""
        words = ", ".join(label for word, label in self.choices if word in value) if self.kind == CHOICES else value
        return self.says.format(words) if self.says else ""


@dataclass(frozen=True)
class Product:
    name: str                                  # as a buyer reads it
    what: str                                  # one sentence on the page where it is sold
    entitlements: dict[str, Entitlement]       # every plan of the product says something to each


PRODUCTS: dict[str, Product] = {
    "ai": Product(
        "UltraAI Cloud", "Chat, translation and more by models that run on our servers instead of your computer, in every application that uses UltraAI.", {
            "ai.cloud": Entitlement(ALWAYS, "Cloud AI"),
            "ai.allowance": Entitlement(
                NUMBER, "Allowance a month", help="What the account may use up in a month at what it costs us, in thousandths of a euro: 4500 are 4.50. "
                "No buyer is told this number.", told=False),
            "ai.capabilities": Entitlement(CHOICES, "Services", "{}", choices=(
                ("chat", "Chat"), ("translate", "Translation"), ("transcribe", "Speech to text"), ("vision", "Reading pictures"), ("embeddings", "Search by meaning"))),
            "ai.models": Entitlement(CHOICES, "Models", "Models: {}", choices=(("standard", "Standard"), ("large", "Large"))),
        }),
    # For the one account that pays. Several seats on one order, and a company that gives them out, are not built.
    "chatcube": Product(
        "ChatCube Enterprise", "Meetings in ChatCube: whoever has the plan holds them, and whoever is invited joins without one.", {
            "chatcube.meetings": Entitlement(ALWAYS, "Meetings"),
            "chatcube.meeting_people": Entitlement(NUMBER, "People in a meeting", "Meetings of up to {} people"),
            "chatcube.meeting_minutes": Entitlement(NUMBER, "Minutes a meeting lasts", "Up to {} minutes each"),
        }),
}


def clean(product: str, grants: dict) -> dict:
    """What a plan of this product allows, checked and complete: nothing of
    it is left out, and nothing is in it that the product does not have."""
    known = PRODUCTS[product].entitlements
    if unknown := sorted(set(grants) - set(known)):
        raise Wrong(f"{PRODUCTS[product].name} has nothing called {', '.join(unknown)}.")
    return {key: entitlement.clean(grants.get(key)) for key, entitlement in known.items()}


def lines(product: str, grants: dict) -> list[str]:
    """Of what a plan allows, what the page where it is sold says."""
    known = PRODUCTS[product].entitlements if product in PRODUCTS else {}
    return [line for key, entitlement in known.items() if key in grants and (line := entitlement.line(grants[key]))]


def told(product: str, grants: dict) -> dict:
    """Of what a plan allows, what everybody may read."""
    known = PRODUCTS[product].entitlements if product in PRODUCTS else {}
    return {key: value for key, value in grants.items() if key in known and known[key].told}
