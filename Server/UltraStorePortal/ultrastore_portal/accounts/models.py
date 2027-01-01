"""A person at the portal: the email is the sign-in name, proven by a mailed
link before the first sign-in. A publisher's people and the operator's
staff are the same kind of account; what one may do comes from the
publisher memberships (store.PublisherMember) and, for the operator's
staff, from is_staff and the role (roles.py).

Version: 0.9.0 - the operator's role; the second factor (TwoFactor,
                 two_factor.py) and the sign-ins of the team's applications
                 (OperatorSession, operators.py); a new password ends those too
Version: 0.8.0 - closed, deleting and erased (closure.py)
Version: 0.4.0 - a new password ends every grant and sign-in (save)
Version: 0.1.0
"""

from __future__ import annotations

from django.contrib.auth.models import AbstractBaseUser, BaseUserManager, PermissionsMixin
from django.core import signing
from django.db import models
from django.utils import timezone

from .roles import ROLES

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
        extra.setdefault("email_verified", True)
        return self._create(email, password, **extra)

    def get_by_natural_key(self, email: str):
        return self.get(email=(email or "").strip().lower())


class User(AbstractBaseUser, PermissionsMixin):
    email = models.EmailField(unique=True)
    name = models.CharField(max_length=120, blank=True)
    email_verified = models.BooleanField(default=False)
    is_staff = models.BooleanField("operator", default=False, help_text="May open the operator's pages and the admin site.")
    # What an operator may change (roles.py). It says
    # nothing on an account that is not the operator's.
    operator_role = models.CharField("operator's role", max_length=16, blank=True, choices=[(role, role) for role in ROLES],
                                     help_text="What an operator may change: an admin everything but UltraVerify's checks, a reviewer the review and the publish, "
                                               "support the reports and suspensions, a verifier UltraVerify's checks (with two-factor sign-in on), "
                                               "an auditor nothing. Empty on an operator: admin.")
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
        super().save(*args, **kwargs)
        if changed:
            from ..identity import provider   # the identity app's models name this one
            provider.password_changed(self, keep_sid=getattr(self, "keep_sign_in", ""))
            OperatorSession.objects.filter(user=self, ended__isnull=True).update(ended=timezone.now())

    @property
    def role(self) -> str:
        """The operator's role, empty for everybody else. An operator with
        no role named is an admin - what every operator was before there
        were roles."""
        if not (self.is_staff and self.is_active):
            return ""
        return self.operator_role or "admin"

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


class OperatorSession(models.Model):
    """An operator signed in at one of the team's applications
    (operators.py). The application holds the token; here is its hash. What
    the operator may do is read from the account at every call, so a changed
    role or an account that is no longer the operator's counts at once."""

    user = models.ForeignKey(User, on_delete=models.CASCADE, related_name="operator_sessions")
    token_hash = models.CharField(max_length=64, unique=True)
    created = models.DateTimeField(default=timezone.now)
    expires = models.DateTimeField()
    ended = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["-id"]

    def __str__(self) -> str:
        return f"{self.user} since {self.created:%Y-%m-%d %H:%M}"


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
