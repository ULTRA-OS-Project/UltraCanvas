"""What UltraVerify knows about each kind of organisation, and how long
things last (Docs/Research/UltraVerifyDesignProposal.md, 5.3 and 5.7).

Version: 0.2.0 - people: the ages a service may ask for, pictures, phone numbers, codes to show, what a scope says
Version: 0.1.0
"""

from __future__ import annotations

from dataclasses import dataclass

from ..billing.tax import EU


@dataclass(frozen=True)
class Kind:
    key: str
    name: str
    mark: str                   # what the public page says
    exists: str                 # where the operator finds that it exists, and its address
    acts: str                   # what shows that a person may act for it
    two_operators: bool = False
    is_person: bool = False     # the organisation is one person: their identity check is the authority


KINDS: dict[str, Kind] = {kind.key: kind for kind in (
    Kind("company", "Company in a register", "Confirmed company",
         "The entry in the company register.",
         "Named in the register as managing director, or a written authority from somebody who is."),
    Kind("trader", "Sole trader or freelancer", "Confirmed trader",
         "The trade licence, or the entry VIES gives for the VAT id.",
         "It is the person: the name in the record is the name of the identity check.", is_person=True),
    Kind("association", "Association, foundation, charity or church", "Confirmed organisation",
         "The register of associations or foundations, or the authority that recognises it.",
         "A board member named in the register, or a written authority from the board."),
    Kind("school", "School", "Confirmed school",
         "The school directory of its state or country, with the school's number.",
         "The head, or a written authority on the school's paper."),
    Kind("university", "University", "Confirmed university",
         "The state's list of recognised universities, or the research registry ROR.",
         "A written authority of the administration.", two_operators=True),
    Kind("authority", "Public authority", "Confirmed public authority",
         "The state's own directory of its authorities.",
         "A written authority of its head.", two_operators=True),
)}
KIND_CHOICES = [(kind.key, kind.name) for kind in KINDS.values()]

# Where an operator looks things up. A link, not an interface: the German
# register's terms allow a person to look and forbid copying it by program.
SOURCES: dict[str, list[tuple[str, str]]] = {
    "company": [("German company register", "https://www.handelsregister.de/"), ("Company registers of the EU", "https://e-justice.europa.eu/"),
                ("GLEIF, large companies worldwide", "https://search.gleif.org/")],
    "trader": [("VIES, EU VAT ids", "https://ec.europa.eu/taxation_customs/vies/")],
    "association": [("German register of associations", "https://www.handelsregister.de/")],
    "school": [("School directories of the German states",
                "https://www.bildungsserver.de/schuladressverzeichnisse-der-statistischen-landesaemter-11341-de.html")],
    "university": [("German universities (Hochschulkompass)", "https://www.hochschulkompass.de/"), ("ROR, research organisations", "https://ror.org/")],
    "authority": [("German federal authorities", "https://www.service.bund.de/")],
}

# How long things last.
VAT_MONTHS = 6
DOMAIN_MONTHS = 6
CONFIRMED_MONTHS = 24
RENEW_BEFORE_DAYS = 60          # an operator looks at a confirmation again this long before it ends
LOOK_AGAIN_DAYS = 14            # the portal looks up a VAT id and a domain again this long before their proof ends
IDENTITY_YEARS = 10             # at most; the document's own end comes first
LETTER_DAYS = 60
LETTER_TRIES = 5
LETTERS_PER_CASE = 3
LETTER_AGAIN_DAYS = 14          # a letter that did not come is asked for again after this
LAPSE_DAYS = 90
EVIDENCE_DAYS = 14
INVITATION_DAYS = 14
OPEN_CASES = 5                  # of one account at a time
ADULT = 18
YOUNGEST = 16                   # who is checked at all: for a child a guardian speaks (phase 4), and nobody asks it for a document
AGES = (13, 14, 15, 16, 18)     # what a service may want to know of somebody's age
TOLD_MONTHS = 24                # how long it is written down who was told what
SHOW_SECONDS = 300              # a code somebody shows is good so long

EVIDENCE_MB = 10
EVIDENCE_PER_CASE = 5
# What a paper may be: its first bytes, and what it is then sent as.
EVIDENCE_TYPES = {b"%PDF-": "application/pdf", b"\x89PNG\r\n\x1a\n": "image/png", b"\xff\xd8\xff": "image/jpeg"}

# A picture of an identity document (methods/picture.py).
PICTURE_SIDE = 2400             # the most, in pixels
PICTURE_LEAST = 400
COPY_FOR = "Copy for UltraVerify"

# A code texted to a phone (methods/phone.py).
PHONE_MINUTES = 10
PHONE_TRIES = 5
TEXT_DAYS = 30                  # the days AFFILIATE_TEXTS_PER_MONTH counts; a row goes a day later

DOCUMENTS = [("passport", "Passport"), ("id_card", "Identity card"), ("residence_permit", "Residence permit")]


def country_name(code: str) -> str:
    return EU.get(code, code)
