"""Whether two email addresses are the same one.

A database may find more than what was asked for: MySQL's and MariaDB's usual
collations take "á" for "a", and an upper-case comparison takes the Turkish
"ı" for "i". For a list that is a convenience. For the question whose mailbox
somebody proved to read it is a hole: anna@exámple.org is another mailbox than
anna@example.org. So what a database found by address is compared here again,
letter by letter, wherever it opens something."""

from __future__ import annotations

from .models import User


def plain(email: str) -> str:
    return (email or "").strip().lower()


def same(one: str, other: str) -> bool:
    return bool(plain(one)) and plain(one) == plain(other)


def account_of(email: str) -> User | None:
    """The account with exactly this address."""
    return next((user for user in User.objects.filter(email=plain(email)) if same(user.email, email)), None) if "\0" not in (email or "") else None
