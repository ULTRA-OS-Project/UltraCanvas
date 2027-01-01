"""What UltraVerify keeps. Everything it produces is a **proof**: one
statement, about one person or one organisation, with who says so, how, and
until when it holds.

    Organisation     a company, a school, an authority ...: what it is called and where it is
    Representative   an account that may act for one
    Invitation       somebody a representative asked to act for it as well
    Case             one check, with its state
    Proof            what came out of it
    Letter           a code on its way to the address in the record
    Call             a video call: asked for, set, held
    Evidence         a paper or a picture sent in, encrypted, until it is decided on
    Message          what was asked, answered, refused and replied in a case
    PhoneCode        a code texted to a number: the number is not in it
    Mark             an adult who wants *Identity checked* beside their name
    Disclosure       who was told what, and when

- **An account is named by its number and by nothing else**: no foreign key,
  so the tables can be moved to a database of their own (db.py) or to
  another server.
- **No table holds a checked person's name or birthday in clear text**: they
  are in `Proof.sealed` (seal.py), and so is what an operator noted about who
  may act (`Representative.sealed`, the record's). No table holds a document's
  number at all.
- An organisation's register entry - number, name, address - is public and
  kept as it was read. A sole trader's name is the organisation's.

Only services.py, people.py and told.py write here; other modules call them
and never read these tables.

Version: 0.2.0 - people: AGE and PHONE, Case.way, PhoneCode, Mark, Disclosure
Version: 0.1.0
"""

from __future__ import annotations

import datetime as dt
import secrets

from django.db import models
from django.db.models import Q
from django.utils import timezone

from . import constants
from .constants import KIND_CHOICES, KINDS

LETTERS = "abcdefghjkmnpqrstuvwxyz23456789"   # none that is taken for another


def new_id() -> str:
    """An address nobody guesses their way through: 31^12."""
    return "".join(secrets.choice(LETTERS) for _ in range(12))


def new_token() -> str:
    return secrets.token_hex(16)


class ProofQuerySet(models.QuerySet):
    def valid(self, today: dt.date | None = None):
        return self.filter(withdrawn_at__isnull=True).filter(Q(valid_until__isnull=True) | Q(valid_until__gte=today or timezone.localdate()))


class OrganisationQuerySet(models.QuerySet):
    def confirmed(self):
        return self.filter(pk__in=Proof.objects.valid().filter(kind=Proof.CONFIRMED).values("organisation"))


class Organisation(models.Model):
    public_id = models.CharField(max_length=16, unique=True, default=new_id, editable=False)
    kind = models.CharField(max_length=16, choices=KIND_CHOICES)
    # As applied for, and from the first record on as the record has it.
    name = models.CharField(max_length=200)
    drawn = models.CharField(max_length=200, blank=True, db_index=True)   # names.drawn(name): what the eye takes it for
    country = models.CharField(max_length=2)
    domain = models.CharField(max_length=253, blank=True)
    domain_token = models.CharField(max_length=32, default=new_token, editable=False)
    vat_id = models.CharField(max_length=20, blank=True)
    # What VIES said the last time: {"state", "at", "name", "reference"} (methods/vies.py).
    vat_answer = models.JSONField(default=dict, blank=True)
    created = models.DateTimeField(default=timezone.now)

    objects = OrganisationQuerySet.as_manager()

    class Meta:
        ordering = ["name", "id"]

    def __str__(self) -> str:
        return self.public_id

    @property
    def kind_of(self) -> constants.Kind:
        return KINDS[self.kind]

    @property
    def country_name(self) -> str:
        return constants.country_name(self.country)

    def proof(self, kind: str) -> "Proof | None":
        """The proof of a kind that holds today."""
        return self.proofs.valid().filter(kind=kind).order_by("-id").first()

    @property
    def record(self) -> "Proof | None":
        """The register entry as an operator read it."""
        return self.proof(Proof.REGISTERED)

    @property
    def confirmed(self) -> "Proof | None":
        return self.proof(Proof.CONFIRMED)


class Case(models.Model):
    ORGANISATION, IDENTITY, RENEWAL = "organisation", "identity", "renewal"
    PURPOSES = [(ORGANISATION, "An organisation"), (IDENTITY, "A person's identity"), (RENEWAL, "A confirmation looked at again")]
    APPLICANT, OPERATOR = "applicant", "operator"
    CONFIRMED, REFUSED, LAPSED = "confirmed", "refused", "lapsed"
    STATES = [(APPLICANT, "Waiting for the applicant"), (OPERATOR, "Waiting for an operator"), (CONFIRMED, "Confirmed"), (REFUSED, "Refused"),
              (LAPSED, "Lapsed")]
    OPEN = (APPLICANT, OPERATOR)
    CALL, PICTURE = "call", "picture"   # how a person wants to be checked

    public_id = models.CharField(max_length=16, unique=True, default=new_id, editable=False)
    purpose = models.CharField(max_length=16, choices=PURPOSES)
    organisation = models.ForeignKey(Organisation, null=True, blank=True, on_delete=models.CASCADE, related_name="cases")
    # The account that asked, by its number; None for a look the portal asked for.
    account = models.BigIntegerField(null=True, blank=True, db_index=True)
    state = models.CharField(max_length=16, choices=STATES, default=OPERATOR, db_index=True)
    since = models.DateTimeField(default=timezone.now)          # in this state
    # What the applicant said when they asked: register, number, position, how they may act.
    said = models.JSONField(default=dict, blank=True)
    note = models.CharField(max_length=300, blank=True)          # why the portal opened it
    letter_wanted = models.BooleanField(default=True)
    # The first of two operators, for the kinds that need two.
    first_by = models.BigIntegerField(null=True, blank=True)
    first_at = models.DateTimeField(null=True, blank=True)
    # A refusal, the one reply to it, and that it is final.
    refused_by = models.BigIntegerField(null=True, blank=True)
    replied_at = models.DateTimeField(null=True, blank=True)
    decided_by = models.BigIntegerField(null=True, blank=True)
    decided_at = models.DateTimeField(null=True, blank=True)
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["since", "id"]

    def __str__(self) -> str:
        return self.public_id

    @property
    def is_open(self) -> bool:
        return self.state in self.OPEN

    @property
    def about_a_person(self) -> bool:
        """The check of one person: alone, or as somebody an organisation invited."""
        return self.purpose == self.IDENTITY

    @property
    def way(self) -> str:
        return self.PICTURE if self.about_a_person and self.said.get("way") == self.PICTURE else self.CALL

    @property
    def youngest(self) -> int:
        """Whoever acts for an organisation is an adult."""
        return constants.ADULT if self.organisation_id else constants.YOUNGEST

    @property
    def replied(self) -> bool:
        """A refusal was answered and waits for a second operator."""
        return self.is_open and self.replied_at is not None and self.refused_by is not None

    @property
    def may_reply(self) -> bool:
        return self.state == self.REFUSED and self.replied_at is None

    @property
    def lapses_on(self) -> dt.date:
        return timezone.localtime(self.since).date() + dt.timedelta(days=constants.LAPSE_DAYS)


class Proof(models.Model):
    IDENTITY, AGE, PHONE = "identity", "age", "phone"
    PERSONAL = (IDENTITY, AGE, PHONE)
    DOMAIN, REGISTERED, VAT, ADDRESS, CONFIRMED = "domain", "registered", "vat", "address", "confirmed"
    KINDS = [(IDENTITY, "Identity"), (AGE, "Age"), (PHONE, "Phone number"), (DOMAIN, "Internet domain"), (REGISTERED, "Register entry"), (VAT, "VAT id"), (ADDRESS, "Postal address"),
             (CONFIRMED, "Confirmed")]
    # What happened. Not "low", "substantial" and "high": those mean something in EU law.
    SEEN, MET, PROVEN = "seen", "met", "proven"
    STRENGTHS = [(SEEN, "Seen"), (MET, "Met"), (PROVEN, "Proven")]
    RANK = {"": 0, SEEN: 1, MET: 2, PROVEN: 3}

    kind = models.CharField(max_length=16, choices=KINDS, db_index=True)
    account = models.BigIntegerField(null=True, blank=True, db_index=True)
    organisation = models.ForeignKey(Organisation, null=True, blank=True, on_delete=models.CASCADE, related_name="proofs")
    case = models.ForeignKey(Case, null=True, blank=True, on_delete=models.SET_NULL, related_name="proofs")
    method = models.CharField(max_length=16)
    strength = models.CharField(max_length=8, choices=STRENGTHS, blank=True)
    facts = models.JSONField(default=dict, blank=True)            # never a person's name or birthday
    sealed = models.TextField(blank=True)                         # those, or what a register entry says about people (seal.py)
    seal_id = models.CharField(max_length=32, default=new_token, editable=False)   # what the sealed value belongs to
    person_hash = models.CharField(max_length=64, blank=True, db_index=True)   # of the person, or of a phone number
    by = models.BigIntegerField(null=True, blank=True)            # the operator; None: the portal
    at = models.DateTimeField(default=timezone.now)
    valid_until = models.DateField(null=True, blank=True, db_index=True)
    withdrawn_at = models.DateTimeField(null=True, blank=True)
    withdrawn_by = models.BigIntegerField(null=True, blank=True)
    withdrawn_why = models.CharField(max_length=300, blank=True)

    objects = ProofQuerySet.as_manager()

    class Meta:
        ordering = ["-id"]
        constraints = [models.CheckConstraint(name="a_proof_is_about_one", condition=(
            Q(account__isnull=False, organisation__isnull=True) | Q(account__isnull=True, organisation__isnull=False)))]

    def __str__(self) -> str:
        return f"{self.kind} {self.pk}"

    def at_least(self, strength: str) -> bool:
        return self.RANK[self.strength] >= self.RANK[strength]

    @property
    def holds(self) -> bool:
        return self.withdrawn_at is None and (self.valid_until is None or self.valid_until >= timezone.localdate())


class Representative(models.Model):
    REGISTER, AUTHORITY, SELF, APPOINTED = "register", "authority", "self", "appointed"
    BASES = [(REGISTER, "Named in the register"), (AUTHORITY, "Written authority"), (SELF, "It is the person"), (APPOINTED, "Added by a representative")]
    CHECKED = (REGISTER, AUTHORITY, SELF)   # an operator looked at it: these may add others

    organisation = models.ForeignKey(Organisation, on_delete=models.CASCADE, related_name="representatives")
    account = models.BigIntegerField(db_index=True)
    basis = models.CharField(max_length=16, choices=BASES)
    sealed = models.TextField(blank=True)                        # what the operator saw: it names who signed (seal.py)
    by = models.BigIntegerField(null=True, blank=True)           # the operator, or the representative who added them
    created = models.DateTimeField(default=timezone.now)
    ended_at = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["id"]

    def __str__(self) -> str:
        return f"account {self.account} for {self.organisation}"


class Invitation(models.Model):
    """The address is here until it is accepted or its days are over."""

    organisation = models.ForeignKey(Organisation, on_delete=models.CASCADE, related_name="invitations")
    email = models.EmailField()
    token = models.CharField(max_length=32, unique=True, default=new_token)
    by = models.BigIntegerField()
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["id"]

    def __str__(self) -> str:
        return f"invitation {self.pk}"


class Letter(models.Model):
    """The code is on the paper and nowhere else: here is its hash."""

    case = models.ForeignKey(Case, on_delete=models.CASCADE, related_name="letters")
    address = models.TextField()                                  # as the record had it
    code_hash = models.CharField(max_length=64)
    by = models.BigIntegerField()
    created = models.DateTimeField(default=timezone.now)
    expires = models.DateTimeField()
    tries = models.PositiveSmallIntegerField(default=0)
    used_at = models.DateTimeField(null=True, blank=True)
    void_at = models.DateTimeField(null=True, blank=True)         # another letter took its place, or the record changed

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"letter {self.pk}"

    @property
    def live(self) -> bool:
        return self.used_at is None and self.void_at is None and self.tries < constants.LETTER_TRIES and self.expires > timezone.now()


class Call(models.Model):
    ASKED, SET, HELD, OVER = "asked", "set", "held", "over"
    STATES = [(ASKED, "Asked for"), (SET, "Set"), (HELD, "Held"), (OVER, "Called off")]

    case = models.ForeignKey(Case, on_delete=models.CASCADE, related_name="calls")
    state = models.CharField(max_length=8, choices=STATES, default=ASKED)
    wish = models.CharField(max_length=500, blank=True)           # when it suits the person
    at = models.DateTimeField(null=True, blank=True)
    link = models.URLField(max_length=500, blank=True)
    by = models.BigIntegerField(null=True, blank=True)
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"call {self.pk}"


class Evidence(models.Model):
    """A paper or a picture sent in: the file is encrypted under a key of its own, and
    that key is sealed here. The row gone, the file is noise wherever a copy
    of it may be."""

    case = models.ForeignKey(Case, on_delete=models.CASCADE, related_name="evidence")
    file_id = models.CharField(max_length=32, unique=True, default=new_token, editable=False)
    sealed_key = models.TextField()
    media_type = models.CharField(max_length=40)
    size = models.PositiveIntegerField()
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["id"]
        verbose_name_plural = "evidence"

    @property
    def kind_name(self) -> str:
        return self.media_type.rpartition("/")[2].upper()   # PDF, PNG, JPEG

    def __str__(self) -> str:
        return f"paper {self.pk}"


class Message(models.Model):
    ASK, ANSWER, REFUSAL, REPLY, RESUMED = "ask", "answer", "refusal", "reply", "resumed"
    KINDS = [(ASK, "Question"), (ANSWER, "Answer"), (REFUSAL, "Refused"), (REPLY, "Reply to the refusal"), (RESUMED, "Taken up again")]

    case = models.ForeignKey(Case, on_delete=models.CASCADE, related_name="messages")
    kind = models.CharField(max_length=8, choices=KINDS)
    account = models.BigIntegerField(null=True, blank=True)       # who wrote it
    text = models.TextField(max_length=4000)
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        ordering = ["id"]

    def __str__(self) -> str:
        return f"{self.kind} {self.pk}"

    @property
    def from_operator(self) -> bool:
        return self.kind in (self.ASK, self.REFUSAL, self.RESUMED)


class PhoneCode(models.Model):
    """A code texted to a number, which is here as its keyed hash and its last
    two digits. What the limits count by; a row goes after a month."""

    account = models.BigIntegerField(db_index=True)
    number_hash = models.CharField(max_length=64, db_index=True)
    ends = models.CharField(max_length=2)
    seal_id = models.CharField(max_length=32, default=new_token, editable=False)
    code_hash = models.CharField(max_length=64)
    sent = models.DateTimeField(default=timezone.now, db_index=True)
    expires = models.DateTimeField()
    tries = models.PositiveSmallIntegerField(default=0)
    used_at = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"code {self.pk}"


class Mark(models.Model):
    """An adult who wants others to see that their identity is checked. It is
    beside one name and no other: here is that name's keyed hash."""

    account = models.BigIntegerField(unique=True)
    public_id = models.CharField(max_length=16, unique=True, default=new_id, editable=False)
    name_hash = models.CharField(max_length=64)
    created = models.DateTimeField(default=timezone.now)

    def __str__(self) -> str:
        return f"mark {self.public_id}"


class Disclosure(models.Model):
    """A service was told something about a person: which statement, not what
    it said of them. Kept for constants.TOLD_MONTHS after the last time."""

    account = models.BigIntegerField(db_index=True)
    client = models.CharField(max_length=64)                      # the service, by its id at the account's sign-in
    client_name = models.CharField(max_length=120)                # as it was called then
    scope = models.CharField(max_length=32)
    strength = models.CharField(max_length=8, blank=True)
    about = models.JSONField(default=list, blank=True)            # the organisations named, by their public ids
    first_at = models.DateTimeField(default=timezone.now)
    last_at = models.DateTimeField(default=timezone.now, db_index=True)
    ended_at = models.DateTimeField(null=True, blank=True)        # from then on the service is told nothing
    ended_by_person = models.BooleanField(default=False)          # they took it back; else the proof is over

    class Meta:
        ordering = ["-last_at", "-id"]

    def __str__(self) -> str:
        return f"{self.scope} to {self.client}"
