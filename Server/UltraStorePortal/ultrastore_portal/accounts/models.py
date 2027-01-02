"""A person at the portal: the email is the sign-in name, proven by a mailed
link before the first sign-in. A publisher's people and the operator's
staff are the same kind of account; what one may do comes from the
publisher memberships (store.PublisherMember) and, for the operator's
staff, from is_staff and the roles (roles.py).
"""

from __future__ import annotations

import datetime as dt

from django.conf import settings
from django.contrib.auth.models import AbstractBaseUser, BaseUserManager, PermissionsMixin
from django.core import signing
from django.db import models
from django.utils import timezone

from .roles import named, permissions_of

VERIFY_SALT = "ultrastore-portal.verify-email"
VERIFY_MAX_AGE = 2 * 24 * 3600


class UserManager(BaseUserManager):
    use_in_migrations = True

    def _create(self, email: str, password: str | None, **extra):
        if not email:
            raise ValueError("An account needs an email address")
        user = self.model(email=self.normalize_email(email).lower(), **extra)
        user.set_password(password)
        user.save(using=self._db)
        return user

    def create_user(self, email: str, password: str | None = None, **extra):
        extra.setdefault("is_staff", False)
        extra.setdefault("is_superuser", False)
        return self._create(email, password, **extra)

    def create_superuser(self, email: str, password: str | None = None, **extra):
        extra["is_staff"] = True
        extra["is_superuser"] = True
        extra.setdefault("operator_roles", ["admin"])
        extra.setdefault("email_verified", True)
        return self._create(email, password, **extra)

    def get_by_natural_key(self, email: str):
        return self.get(email=(email or "").strip().lower())


class User(AbstractBaseUser, PermissionsMixin):
    email = models.EmailField(unique=True)
    name = models.CharField(max_length=120, blank=True)
    email_verified = models.BooleanField(default=False)
    is_staff = models.BooleanField("operator", default=False, help_text="May open the operator's pages and the admin site.")
    # What an operator opens and may change (roles.py). They say nothing on an
    # account that is not the operator's; an operator without one opens nothing.
    operator_roles = models.JSONField("operator's roles", default=list, blank=True, help_text="What an operator opens and may change: see accounts/roles.py.")
    # Beside the team's answers, where people read them; empty: the account's name.
    operator_name = models.CharField("name shown to people", max_length=80, blank=True)
    # From this day on an operator without the second factor opens nothing but the page where it is set up.
    second_factor_due = models.DateField(null=True, blank=True)
    is_active = models.BooleanField(default=True)
    date_joined = models.DateTimeField(default=timezone.now)
    # Leaving (closure.py): closed by the person and kept to be reactivated;
    # a deletion asked for and its grace; the day either is erased; erased.
    closed_at = models.DateTimeField(null=True, blank=True)
    deletion_requested_at = models.DateTimeField(null=True, blank=True)
    erase_after = models.DateField(null=True, blank=True, db_index=True)
    erased_at = models.DateTimeField(null=True, blank=True)

    ACTIVE, CLOSED, DELETING, ERASED = "active", "closed", "deleting", "erased"

    objects = UserManager()

    USERNAME_FIELD = "email"
    EMAIL_FIELD = "email"
    REQUIRED_FIELDS: list[str] = []

    class Meta:
        ordering = ["email"]

    def __str__(self) -> str:
        return self.email

    def save(self, *args, **kwargs):
        """A new password ends what the old one started, wherever it was
        set - the account's pages, the admin site, the command line: every
        service's grant with its tokens, and every sign-in (but the one the
        change is made in, which a page names in `keep_sign_in`)."""
        changed = self._password is not None and self.pk is not None
        if self.is_staff and self.second_factor_due is None:   # whoever becomes an operator, wherever it was said
            self.second_factor_due = timezone.localdate() + dt.timedelta(days=settings.OPERATOR_TWO_FACTOR_DAYS)
            if kwargs.get("update_fields") is not None:
                kwargs["update_fields"] = {*kwargs["update_fields"], "second_factor_due"}
        super().save(*args, **kwargs)
        if changed:
            from ..identity import provider   # the identity app's models name this one
            provider.password_changed(self, keep_sid=getattr(self, "keep_sign_in", ""))
            OperatorSession.objects.filter(user=self, ended__isnull=True).update(ended=timezone.now())

    @property
    def roles(self) -> list[str]:
        """The operator's roles; none for everybody else, and none for an
        operator who was given none: they open nothing."""
        return named(self.operator_roles or []) if self.is_staff and self.is_active else []

    @property
    def role(self) -> str:
        """The roles in words, empty for everybody who has none."""
        return ", ".join(self.roles)

    @property
    def permissions(self) -> frozenset[str]:
        return permissions_of(self.roles)

    def may(self, permission: str) -> bool:
        return permission in self.permissions

    @property
    def shown_to_people(self) -> str:
        """Who an answer of the team is from, as its reader sees it: never
        the address; empty where the account has no name."""
        return (self.operator_name or self.name).strip()

    @property
    def state(self) -> str:
        if self.erased_at:
            return self.ERASED
        if self.closed_at:
            return self.CLOSED
        if self.deletion_requested_at:
            return self.DELETING
        return self.ACTIVE

    @property
    def display_name(self) -> str:
        return self.name or self.email.split("@", 1)[0]

    def get_full_name(self) -> str:
        return self.display_name

    def get_short_name(self) -> str:
        return self.display_name

    def verification_token(self, via: str = "") -> str:
        """The mailed proof of the address. `via` names the service whose
        sign-in request sent the person to register (its client id), so
        that the link can say where to go back to when the browser it is
        opened in cannot go there by itself."""
        data = {"u": self.pk, "e": self.email}
        if via:
            data["c"] = via
        return signing.dumps(data, salt=VERIFY_SALT)

    @staticmethod
    def verification_via(token: str) -> str:
        try:
            return str(signing.loads(token, salt=VERIFY_SALT, max_age=VERIFY_MAX_AGE).get("c") or "")
        except (signing.BadSignature, AttributeError):
            return ""

    @classmethod
    def from_verification_token(cls, token: str) -> "User | None":
        try:
            data = signing.loads(token, salt=VERIFY_SALT, max_age=VERIFY_MAX_AGE)
            return cls.objects.get(pk=data["u"], email=data["e"])
        except (signing.BadSignature, cls.DoesNotExist, KeyError, TypeError):
            return None


class TwoFactor(models.Model):
    """An account's second factor (two_factor.py): the authenticator's
    secret, on from `enabled_at`, and the recovery codes not yet used, each
    as its hash."""

    user = models.OneToOneField(User, on_delete=models.CASCADE, related_name="two_factor")
    secret = models.CharField(max_length=64)
    enabled_at = models.DateTimeField(null=True, blank=True)
    recovery = models.JSONField(default=list, blank=True)
    # The time step of the last code taken: a code is good once.
    last_step = models.BigIntegerField(default=0)
    created = models.DateTimeField(default=timezone.now)

    class Meta:
        verbose_name = "second factor"

    def __str__(self) -> str:
        return f"{self.user}: {'on' if self.enabled_at else 'being set up'}"


class FactorRemoval(models.Model):
    """A second factor somebody lost, on its way off the account
    (factor_removal.py): asked for by one operator, confirmed by another,
    and then the person's to stop until `due_at`."""

    PERSON, FACTOR, TEAM = "person", "factor", "team"
    STOPPED_BY = [(PERSON, "The person: that was not me"), (FACTOR, "A sign-in with the second factor"), (TEAM, "The team")]

    user = models.ForeignKey(User, on_delete=models.CASCADE, related_name="factor_removals")
    conversation = models.PositiveBigIntegerField(help_text="The conversation it came from, by its number.")
    again = models.BooleanField(default=False, help_text="Asked for within a day of the person stopping the one before.")
    started_by = models.ForeignKey(User, null=True, on_delete=models.SET_NULL, related_name="+")
    started_at = models.DateTimeField(default=timezone.now)
    confirmed_by = models.ForeignKey(User, null=True, blank=True, on_delete=models.SET_NULL, related_name="+")
    confirmed_at = models.DateTimeField(null=True, blank=True)
    due_at = models.DateTimeField(null=True, blank=True, db_index=True)
    stopped_at = models.DateTimeField(null=True, blank=True)
    stopped_by = models.CharField(max_length=8, choices=STOPPED_BY, blank=True)
    done_at = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["-id"]
        constraints = [models.UniqueConstraint(fields=["user"], condition=models.Q(stopped_at__isnull=True, done_at__isnull=True), name="one_open_factor_removal")]

    def __str__(self) -> str:
        return f"{self.user}: {'over' if self.stopped_at or self.done_at else 'waiting'}"


class OperatorSession(models.Model):
    """An operator signed in at one of the team's applications
    (operators.py). The application holds the token; here is its hash. What
    the operator may do is read from the account at every call, so a changed
    role or an account that is no longer the operator's counts at once."""

    user = models.ForeignKey(User, on_delete=models.CASCADE, related_name="operator_sessions")
    token_hash = models.CharField(max_length=64, unique=True)
    # What it calls itself ("UltraAdminSupport 0.1.0"), for whoever looks where they are signed in.
    application = models.CharField(max_length=80, blank=True)
    created = models.DateTimeField(default=timezone.now)
    expires = models.DateTimeField()
    ended = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.user} since {self.created:%Y-%m-%d %H:%M}"


class StaffInvitation(models.Model):
    """Somebody asked to become an operator (staff.py): the address the mail
    went to, the roles they get with their yes, and who asked."""

    email = models.EmailField(db_index=True)
    roles = models.JSONField(default=list)
    invited_by = models.ForeignKey(User, null=True, on_delete=models.SET_NULL, related_name="+")
    created = models.DateTimeField(default=timezone.now)
    accepted = models.DateTimeField(null=True, blank=True)
    withdrawn = models.DateTimeField(null=True, blank=True)

    DAYS = 7

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.email}: {', '.join(self.roles)}"

    @property
    def until(self) -> dt.datetime:
        return self.created + dt.timedelta(days=self.DAYS)

    @property
    def good(self) -> bool:
        return self.accepted is None and self.withdrawn is None and self.until > timezone.now()


class Counted(models.Model):
    """One thing that happened and is counted: a request at one of the
    account's doors for a network, a mail to an address, a puzzle handed out
    (shield.py). In the database, so that every worker and every address
    counts the same; the network and the address as keyed digests, never as
    themselves; a row goes after two days."""

    what = models.CharField(max_length=24)
    key = models.CharField(max_length=64)
    at = models.DateTimeField(default=timezone.now, db_index=True)

    class Meta:
        indexes = [models.Index(fields=["what", "key", "at"])]

    def __str__(self) -> str:
        return f"{self.what} at {self.at:%Y-%m-%d %H:%M}"
