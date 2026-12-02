"""Settings, from the environment (or a .env file the service manager loads)."""

from __future__ import annotations

import os
from dataclasses import dataclass


@dataclass
class Settings:
    # A URL: mysql://user:password@host:3306/db in production (PostgreSQL
    # works too), sqlite:///path (or a bare path) for tests and development
    # only (ultrastore_db).
    database: str = "sqlite:///ultrafeedback.sqlite3"
    host: str = "127.0.0.1"
    port: int = 8795
    # The account service a person's session token is checked with (GET
    # /v1/me there), and for how long an answer is believed before it is
    # asked again.
    account_url: str = "https://store.ultraos.eu/account"
    account_cache_seconds: int = 300
    # The team: the static token is the bootstrap admin; an operator signed
    # in to the marketplace service carries a session verified with the
    # secret the services share (ultrastore_db.operator_session).
    staff_token: str = ""
    operator_session_secret: str = ""
    # Where an attachment's bytes are kept (under their hash), the largest
    # one taken and how many an item may carry. Empty folder: none taken.
    attachment_dir: str = ""
    max_attachment_mb: int = 10
    max_attachments: int = 8
    # The mail the team's answers go out by, to whoever sent the item, and
    # an item forwarded to a colleague: smtp://user:password@host:587
    # (STARTTLS), smtps://...:465, or empty - then no mail is sent.
    smtp_url: str = ""
    mail_from: str = "UltraFeedback <noreply@localhost>"
    # What one person may write in an hour.
    items_per_hour: int = 20
    comments_per_hour: int = 60

    @classmethod
    def from_environment(cls) -> "Settings":
        s = cls()
        env = os.environ.get
        s.database = env("ULTRAFEEDBACK_DB", s.database)
        s.host = env("ULTRAFEEDBACK_HOST", s.host)
        s.port = int(env("ULTRAFEEDBACK_PORT", s.port))
        s.account_url = env("ULTRAFEEDBACK_ACCOUNT_URL", s.account_url).rstrip("/")
        s.account_cache_seconds = int(env("ULTRAFEEDBACK_ACCOUNT_CACHE_SECONDS", s.account_cache_seconds))
        s.staff_token = env("ULTRAFEEDBACK_STAFF_TOKEN", "").strip()
        s.operator_session_secret = env("ULTRAFEEDBACK_OPERATOR_SESSION_SECRET", "").strip()
        s.attachment_dir = env("ULTRAFEEDBACK_ATTACHMENT_DIR", "")
        s.max_attachment_mb = int(env("ULTRAFEEDBACK_MAX_ATTACHMENT_MB", s.max_attachment_mb))
        s.max_attachments = int(env("ULTRAFEEDBACK_MAX_ATTACHMENTS", s.max_attachments))
        s.smtp_url = env("ULTRAFEEDBACK_SMTP_URL", "").strip()
        s.mail_from = env("ULTRAFEEDBACK_MAIL_FROM", s.mail_from)
        s.items_per_hour = int(env("ULTRAFEEDBACK_ITEMS_PER_HOUR", s.items_per_hour))
        s.comments_per_hour = int(env("ULTRAFEEDBACK_COMMENTS_PER_HOUR", s.comments_per_hour))
        return s

    def configured(self) -> list[str]:
        return [] if self.staff_token else ["ULTRAFEEDBACK_STAFF_TOKEN"]
