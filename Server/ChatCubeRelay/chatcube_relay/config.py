"""Settings, from the environment (or a .env file the service manager loads)."""

from __future__ import annotations

import os
from dataclasses import dataclass, field


def _list(name: str) -> list[str]:
    raw = os.environ.get(name, "")
    return [item.strip() for item in raw.split(",") if item.strip()]


def _on(name: str, default: bool) -> bool:
    """A switch: 0, no, off and false turn it off, anything else on; left
    out or empty is the default."""
    raw = os.environ.get(name, "").strip().lower()
    return raw not in ("0", "no", "off", "false") if raw else default


@dataclass
class Settings:
    database: str = "chatcube-relay.sqlite3"
    host: str = "127.0.0.1"
    port: int = 8790
    token_ttl_seconds: int = 30 * 24 * 3600
    challenge_ttl_seconds: int = 120
    # Envelopes are text messages; files travel peer to peer.
    max_envelope_bytes: int = 64 * 1024
    max_batch: int = 256                 # copies in one POST /v1/messages
    max_group_members: int = 64
    # The devices one ID may link beside its main one (devices.py): every
    # message is sealed once for each device, so not without bound.
    max_devices: int = 5
    # Linking a device (README: "Linking a device"): how long a pairing is
    # open, how many one network address may open in an hour - as recovery
    # starts, many people can share one - and how many a signed-in ID may
    # try to join (a pairing code is short).
    # The emergency logout (README: "Logging a device out"): how long the link
    # e-mailed for one works, and how many an ID may ask for in an hour.
    logout_link_ttl_seconds: int = 30 * 60
    logouts_per_hour: int = 5
    link_ttl_seconds: int = 600
    link_starts_per_client: int = 30
    link_joins_per_hour: int = 30
    # A public group, found and joined by anyone: bigger, but each message is
    # still sealed for every member (one copy each), so not without bound -
    # never more than max_batch, the copies one request carries.
    max_public_group_members: int = 256
    # Messages one member may post into one public group in a minute (a
    # file's parts not counted): spam stays small.
    public_posts_per_minute: int = 30
    # To someone who has not accepted the sender yet: so many messages in a
    # day, and so many such people a day. A request, not a flood.
    messages_before_accepted: int = 30
    strangers_per_day: int = 50
    # An ID chats once its e-mail address is confirmed (README: "Chatting
    # waits for the e-mail address"): until then it sends, calls, adds and
    # joins nothing. Only on a relay that can send e-mail - on one that
    # cannot, nobody could confirm an address.
    require_email: bool = True
    queue_ttl_seconds: int = 30 * 24 * 3600
    # Reports (README: "Reports, and what the operator does about them"): how
    # many one ID may make in a day, how long one is kept once it was decided,
    # and where the operator is told that there is a new one ("" = nowhere:
    # `python -m chatcube_relay.moderate reports` shows them all the same).
    reports_per_day: int = 20
    reports_kept_seconds: int = 180 * 24 * 3600
    reports_to: str = ""
    # Where a user who was blocked, or whose group was closed, can object:
    # said in the message they get.
    support_address: str = ""
    # How soon an ID the operator blocked loses the connections it has open.
    blocked_check_seconds: float = 15
    stun_urls: list[str] = field(default_factory=list)
    turn_urls: list[str] = field(default_factory=list)
    turn_secret: str = ""                # coturn static-auth-secret (use-auth-secret)
    turn_ttl_seconds: int = 12 * 3600
    # This ChatCube's Telegram application (my.telegram.org), handed to signed-in
    # clients by GET /v1/telegram-credentials so the keys live here, not in the
    # application: 0 / "" = not configured.
    telegram_api_id: int = 0
    telegram_api_hash: str = ""

    # ---- account recovery (README: "Account recovery") ----------------------
    # The key the relay encrypts the recovery copies of its users' keys with:
    # 32 random bytes, base64 (`openssl rand -base64 32`). Without it, and
    # without both an e-mail and an SMS sender, the relay offers no recovery.
    recovery_key: str = ""
    # E-mail: an SMTP server. smtp_security: "starttls" (port 587), "ssl"
    # (port 465) or "none" (a local MTA).
    smtp_host: str = ""
    smtp_port: int = 587
    smtp_security: str = "starttls"
    smtp_user: str = ""
    smtp_password: str = ""
    smtp_from: str = ""                  # "ChatCube <no-reply@example.org>"
    # SMS: "budgetsms", "twilio", "webhook" (a POST of {"to", "text"} to a
    # URL, with a Bearer token when one is set), or "" for none.
    sms: str = ""
    # The BudgetSMS account (its control panel shows all three), and the
    # sender the SMS comes from: up to 11 letters and digits, or a number of
    # up to 16 digits.
    budgetsms_username: str = ""
    budgetsms_userid: str = ""
    budgetsms_handle: str = ""
    budgetsms_from: str = "ChatCube"
    twilio_account_sid: str = ""
    twilio_auth_token: str = ""
    twilio_from: str = ""                # the sending number, "+1555..."
    sms_webhook_url: str = ""
    sms_webhook_token: str = ""
    # Development and tests only: every e-mail and SMS is appended to this
    # file (a JSON object per line) instead of being sent.
    outbox: str = ""
    # Where the e-mailed links point: the relay's public https:// address
    # ("https://relay.example.org"). Without it, the address the request came
    # in on - right without a proxy in front, wrong behind one.
    public_url: str = ""
    confirm_link_ttl_seconds: int = 24 * 3600     # an address confirmation link
    recovery_ttl_seconds: int = 30 * 60           # a recovery, its link and its polling
    # An ID whose main device was replaced before: a computer that has the
    # ID's key becomes the main device (README: "With the ID's key") only
    # when none of the ID's devices was connected for so long - the one that
    # was replaced has the key too.
    key_recovery_quiet_seconds: int = 7 * 24 * 3600
    code_ttl_seconds: int = 600          # a code (the phone's) is good for ten minutes
    code_attempts: int = 5               # then it is spent
    sends_per_hour: int = 5              # links or codes to one address or account in an hour
    # Recoveries started from one network address in an hour. Higher than
    # the per-address limit: many people can share one (a company's NAT, a
    # carrier's CGNAT), and each address has its own limit anyway.
    recovery_starts_per_client: int = 30

    @classmethod
    def from_environment(cls) -> "Settings":
        s = cls()
        s.database = os.environ.get("CHATCUBE_RELAY_DB", s.database)
        s.host = os.environ.get("CHATCUBE_RELAY_HOST", s.host)
        s.port = int(os.environ.get("CHATCUBE_RELAY_PORT", s.port))
        s.token_ttl_seconds = int(os.environ.get("CHATCUBE_RELAY_TOKEN_TTL", s.token_ttl_seconds))
        s.stun_urls = _list("CHATCUBE_RELAY_STUN_URLS")
        s.turn_urls = _list("CHATCUBE_RELAY_TURN_URLS")
        s.turn_secret = os.environ.get("CHATCUBE_RELAY_TURN_SECRET", "")
        s.max_public_group_members = min(
            int(os.environ.get("CHATCUBE_RELAY_MAX_PUBLIC_GROUP_MEMBERS", s.max_public_group_members)), s.max_batch)
        s.max_devices = min(int(os.environ.get("CHATCUBE_RELAY_MAX_DEVICES", s.max_devices)), 63)
        s.link_starts_per_client = int(os.environ.get("CHATCUBE_RELAY_LINK_STARTS_PER_CLIENT",
                                                      s.link_starts_per_client))
        s.public_posts_per_minute = int(os.environ.get("CHATCUBE_RELAY_PUBLIC_POSTS_PER_MINUTE",
                                                       s.public_posts_per_minute))
        s.messages_before_accepted = int(os.environ.get("CHATCUBE_RELAY_MESSAGES_BEFORE_ACCEPTED",
                                                        s.messages_before_accepted))
        s.strangers_per_day = int(os.environ.get("CHATCUBE_RELAY_STRANGERS_PER_DAY", s.strangers_per_day))
        s.require_email = _on("CHATCUBE_RELAY_REQUIRE_EMAIL", s.require_email)
        s.reports_per_day = int(os.environ.get("CHATCUBE_RELAY_REPORTS_PER_DAY", s.reports_per_day))
        s.reports_kept_seconds = int(os.environ.get("CHATCUBE_RELAY_REPORTS_KEPT", s.reports_kept_seconds))
        s.reports_to = os.environ.get("CHATCUBE_RELAY_REPORTS_TO", "").strip()
        s.support_address = os.environ.get("CHATCUBE_RELAY_SUPPORT_ADDRESS", "").strip()
        s.telegram_api_id = int(os.environ.get("CHATCUBE_RELAY_TELEGRAM_API_ID", "0") or 0)
        s.telegram_api_hash = os.environ.get("CHATCUBE_RELAY_TELEGRAM_API_HASH", "").strip()
        s.recovery_key = os.environ.get("CHATCUBE_RELAY_RECOVERY_KEY")
        s.smtp_host = os.environ.get("CHATCUBE_RELAY_SMTP_HOST")
        s.smtp_port = int(os.environ.get("CHATCUBE_RELAY_SMTP_PORT", str(s.smtp_port)) or s.smtp_port)
        s.smtp_security = os.environ.get("CHATCUBE_RELAY_SMTP_SECURITY", s.smtp_security).lower()
        s.smtp_user = os.environ.get("CHATCUBE_RELAY_SMTP_USER")
        s.smtp_password = os.environ.get("CHATCUBE_RELAY_SMTP_PASSWORD", "")
        s.smtp_from = os.environ.get("CHATCUBE_RELAY_SMTP_FROM")
        s.sms = os.environ.get("CHATCUBE_RELAY_SMS", s.sms).strip().lower()
        s.budgetsms_username = os.environ.get("CHATCUBE_RELAY_BUDGETSMS_USERNAME", "").strip()
        s.budgetsms_userid = os.environ.get("CHATCUBE_RELAY_BUDGETSMS_USERID", "").strip()
        s.budgetsms_handle = os.environ.get("CHATCUBE_RELAY_BUDGETSMS_HANDLE", "").strip()
        s.budgetsms_from = os.environ.get("CHATCUBE_RELAY_BUDGETSMS_FROM", "").strip() or s.budgetsms_from
        s.twilio_account_sid = os.environ.get("CHATCUBE_RELAY_TWILIO_ACCOUNT_SID")
        s.twilio_auth_token = os.environ.get("CHATCUBE_RELAY_TWILIO_AUTH_TOKEN")
        s.twilio_from = os.environ.get("CHATCUBE_RELAY_TWILIO_FROM")
        s.sms_webhook_url = os.environ.get("CHATCUBE_RELAY_SMS_WEBHOOK_URL")
        s.sms_webhook_token = os.environ.get("CHATCUBE_RELAY_SMS_WEBHOOK_TOKEN")
        s.outbox = os.environ.get("CHATCUBE_RELAY_OUTBOX")
        s.public_url = os.environ.get("CHATCUBE_RELAY_PUBLIC_URL", s.public_url).rstrip("/")
        s.recovery_starts_per_client = int(os.environ.get("CHATCUBE_RELAY_RECOVERY_STARTS_PER_CLIENT", str(s.recovery_starts_per_client))
                                           or s.recovery_starts_per_client)
        s.key_recovery_quiet_seconds = int(os.environ.get("CHATCUBE_RELAY_KEY_RECOVERY_QUIET")
                                           or s.key_recovery_quiet_seconds)
        return s
