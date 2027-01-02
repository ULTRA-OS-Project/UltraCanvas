"""The portal's settings, every one of them from the environment
(ULTRASTORE_PORTAL_<NAME>, deploy/ultrastore-portal.env.example).
"""

from __future__ import annotations

import os
import re
import sys
from decimal import Decimal, InvalidOperation
from pathlib import Path
from urllib.parse import parse_qs, unquote, urlsplit

from django.core.exceptions import ImproperlyConfigured

PACKAGE_DIR_ = Path(__file__).resolve().parent
BASE_DIR = PACKAGE_DIR_.parent


def env(name: str, default: str = "") -> str:
    return os.environ.get("ULTRASTORE_PORTAL_" + name, default).strip()


def env_list(name: str) -> list[str]:
    return [item.strip() for item in env(name).split(",") if item.strip()]


def mailbox_from_url(name: str, url: str) -> dict:
    """imaps://user:password@host/folder?address=abuse@example.org, the
    folder INBOX and the address the user's name unless they are given.
    imap:// begins without TLS and goes over to it before the password is
    sent; only a server on this machine is spoken to without."""
    parts = urlsplit(url)
    setting, user = f"ULTRASTORE_PORTAL_MAILBOX_{name.upper()}", unquote(parts.username or "")
    address = (parse_qs(parts.query).get("address") or [user])[0].strip().lower()
    folder = unquote(parts.path.strip("/")) or "INBOX"
    if parts.scheme not in ("imaps", "imap") or not parts.hostname or not user or not parts.password:
        raise ImproperlyConfigured(f"{setting} is imaps://user:password@host, with %40 for an @ in the user's name")
    if not re.fullmatch(r"[^@\s<>,]+@[^@\s<>,]+", address):
        raise ImproperlyConfigured(f"{setting} does not say its address: ?address=... at its end, where the user's name is none")
    if not folder.isascii() or not folder.isprintable():
        raise ImproperlyConfigured(f"{setting}: a folder's name has letters of ASCII only")
    here = parts.hostname in ("localhost", "127.0.0.1", "::1")
    return {"address": address, "host": parts.hostname, "port": parts.port or (993 if parts.scheme == "imaps" else 143),
            "tls": "always" if parts.scheme == "imaps" else "no" if here else "start", "user": user, "password": unquote(parts.password), "folder": folder}


def database_from_url(url: str) -> dict:
    """mysql://user:password@host:3306/db, postgresql://..., sqlite:///path
    (a bare path means the same) - the URLs the other store services take."""
    if "://" not in url:
        return {"ENGINE": "django.db.backends.sqlite3", "NAME": url}
    parts = urlsplit(url)
    scheme = parts.scheme.lower()
    if scheme == "sqlite":
        return {"ENGINE": "django.db.backends.sqlite3", "NAME": unquote(parts.path[1:] if parts.netloc == "" and parts.path.startswith("//") else parts.path) or ":memory:"}
    engines = {"mysql": "django.db.backends.mysql", "mariadb": "django.db.backends.mysql",
               "postgresql": "django.db.backends.postgresql", "postgres": "django.db.backends.postgresql"}
    if scheme not in engines:
        raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_DB names no known database: {scheme}")
    database = {
        "ENGINE": engines[scheme],
        "NAME": unquote(parts.path.lstrip("/")),
        "USER": unquote(parts.username or ""),
        "PASSWORD": unquote(parts.password or ""),
        "HOST": parts.hostname or "",
        "PORT": str(parts.port or ""),
        "CONN_MAX_AGE": 60,
    }
    query = parse_qs(parts.query)
    if engines[scheme].endswith("mysql"):
        database["OPTIONS"] = {"charset": "utf8mb4"}
        if "unix_socket" in query:
            database["OPTIONS"]["unix_socket"] = query["unix_socket"][0]
    return database


RUNNING_TESTS = len(sys.argv) > 1 and sys.argv[1] == "test"
DEBUG = env("DEBUG", "0") == "1"

SECRET_KEY = env("SECRET_KEY")
if not SECRET_KEY:
    if not (DEBUG or RUNNING_TESTS):
        raise ImproperlyConfigured("Set ULTRASTORE_PORTAL_SECRET_KEY (or ULTRASTORE_PORTAL_DEBUG=1 on a developer's machine)")
    SECRET_KEY = "development-only-not-a-secret"

# The one root the store lives under. There is one store and one catalog:
# every URL the portal writes - the catalog's packages and pictures, the
# services the catalog names, the links in a mail - is this root plus a
# path, never a second host. A developer's machine is its own root.
STORE_ROOT_URL = "https://store.ultraos.eu"
BASE_URL = env("BASE_URL", "http://127.0.0.1:8000" if (DEBUG or RUNNING_TESTS) else STORE_ROOT_URL).rstrip("/")
_base = urlsplit(BASE_URL)
# The account's own root: where a person signs up and signs in, and the
# issuer other services sign in through (identity/hosts.py). Unset, the
# account lives under the store's root, as it did (<root>/account/). Set -
# https://account.ultraos.eu - it is a second host this same service
# answers, and the store's host signs people in through it like any other
# service. It is written into every token for good: choose it before the
# first service is registered, and do not change it afterwards.
ACCOUNT_URL = env("ACCOUNT_URL").rstrip("/")
ACCOUNT_NAME = env("ACCOUNT_NAME", "ULTRA OS account")
_account = urlsplit(ACCOUNT_URL or BASE_URL)
if ACCOUNT_URL:
    if _account.scheme not in ("http", "https") or not _account.hostname or _account.path.strip("/"):
        raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_ACCOUNT_URL is a host's root (https://account.ultraos.eu): {ACCOUNT_URL}")
    if _account.scheme != _base.scheme:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_ACCOUNT_URL and ULTRASTORE_PORTAL_BASE_URL are both https, or both http on a developer's machine")
# UltraVerify (verify/): checking who a person is and who acts for an
# organisation. Off unless switched on: with it off there is no page of it,
# no mark, and publishers are decided on as before. Its own root is a third
# host of this service (https://verify.ultraos.eu); unset, it lives under the
# store's root (<root>/verify/). The address is written into every mark and
# into every letter: choose it before the first organisation is confirmed.
VERIFY = env("VERIFY", "0") == "1"
VERIFY_URL = env("VERIFY_URL").rstrip("/")
_verify = urlsplit(VERIFY_URL if VERIFY and VERIFY_URL else BASE_URL)
if VERIFY_URL:
    _own = urlsplit(VERIFY_URL)
    if _own.scheme not in ("http", "https") or not _own.hostname or _own.path.strip("/"):
        raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_VERIFY_URL is a host's root (https://verify.ultraos.eu): {VERIFY_URL}")
    if _own.scheme != _base.scheme:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_URL and ULTRASTORE_PORTAL_BASE_URL are both https, or both http on a developer's machine")
    if ACCOUNT_URL and _own.netloc.lower() == _account.netloc.lower():
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_URL is a host of its own, not the account's")
# Whether the service answers more than one host.
TWO_HOSTS = len({_base.netloc.lower(), _account.netloc.lower(), _verify.netloc.lower()}) > 1
ALLOWED_HOSTS = env_list("ALLOWED_HOSTS") or sorted({_base.hostname or "localhost", _account.hostname, _verify.hostname})
if DEBUG or RUNNING_TESTS:
    ALLOWED_HOSTS += ["localhost", "127.0.0.1", "testserver"]
HTTPS = _base.scheme == "https"
if HTTPS:
    # With more than one host none is told to trust another: no form is posted
    # from one to the other, and each host's own origin needs no listing
    # (the web server passes Host and X-Forwarded-Proto on, deploy/nginx.conf).
    # Their cookies are __Host- cookies then: bound to the one host that set
    # them, which no other host under ultraos.eu can set or overwrite.
    if TWO_HOSTS:
        SESSION_COOKIE_NAME = "__Host-sessionid"
        CSRF_COOKIE_NAME = "__Host-csrftoken"
    else:
        CSRF_TRUSTED_ORIGINS = [f"https://{_base.netloc}"]
    SESSION_COOKIE_SECURE = True
    CSRF_COOKIE_SECURE = True
    SECURE_PROXY_SSL_HEADER = ("HTTP_X_FORWARDED_PROTO", "https")
    SECURE_HSTS_SECONDS = 31536000
SECURE_CONTENT_TYPE_NOSNIFF = True
SECURE_REFERRER_POLICY = "same-origin"
X_FRAME_OPTIONS = "DENY"
SESSION_COOKIE_HTTPONLY = True
SESSION_COOKIE_SAMESITE = "Lax"

INSTALLED_APPS = [
    "ultrastore_portal.accounts.apps.PortalAdminConfig",   # django.contrib.admin, with the operators' second factor
    "django.contrib.auth",
    "django.contrib.contenttypes",
    "django.contrib.sessions",
    "django.contrib.messages",
    "django.contrib.staticfiles",
    "ultrastore_portal.accounts",
    "ultrastore_portal.identity",
    "ultrastore_portal.store",
    "ultrastore_portal.billing",
    "ultrastore_portal.promote",
    "ultrastore_portal.affiliates",
    "ultrastore_portal.shops",
    "ultrastore_portal.feedback",
    "ultrastore_portal.news",
    "ultrastore_portal.storage",
    "ultrastore_portal.reviews",
    "ultrastore_portal.verify",
]

MIDDLEWARE = [
    "django.middleware.security.SecurityMiddleware",
    "django.contrib.sessions.middleware.SessionMiddleware",
    "ultrastore_portal.identity.hosts.AccountHostMiddleware",   # before anything looks an address up
    "django.middleware.common.CommonMiddleware",
    "django.middleware.csrf.CsrfViewMiddleware",
    "django.contrib.auth.middleware.AuthenticationMiddleware",
    "ultrastore_portal.identity.sessions.SignInMiddleware",
    "django.contrib.messages.middleware.MessageMiddleware",
    "django.middleware.clickjacking.XFrameOptionsMiddleware",
]

ROOT_URLCONF = "ultrastore_portal.urls"
WSGI_APPLICATION = "ultrastore_portal.wsgi.application"

TEMPLATES = [
    {
        "BACKEND": "django.template.backends.django.DjangoTemplates",
        "DIRS": [PACKAGE_DIR_ / "templates"],
        "APP_DIRS": True,
        "OPTIONS": {
            "context_processors": [
                "django.template.context_processors.request",
                "django.contrib.auth.context_processors.auth",
                "django.contrib.messages.context_processors.messages",
                "ultrastore_portal.web.context.portal",
            ],
            # {% load portal_ui %}: a form's field drawn with Bootstrap's classes (web/ui.py).
            "libraries": {"portal_ui": "ultrastore_portal.web.ui", "portal_pictures": "ultrastore_portal.web.pictures",
                          # {% load portal_take_part %}: the invitations to publish and to advertise (web/take_part.py).
                          "portal_take_part": "ultrastore_portal.web.take_part",
                          # {% load portal_seo %}: a page's one address, and what stays out of an index (web/seo.py).
                          "portal_seo": "ultrastore_portal.web.seo",
                          # {% load portal_verify %}: the mark of a seller UltraVerify confirmed (web/verify_mark.py).
                          "portal_verify": "ultrastore_portal.web.verify_mark"},
        },
    },
]

# A database server in production, SQLite for tests and development only
# (Docs/UltraStore/README.md, Decisions).
DATABASES = {"default": database_from_url(env("DB", str(BASE_DIR / "var" / "portal.sqlite3")))}
if DATABASES["default"]["ENGINE"].endswith("sqlite3") and DATABASES["default"]["NAME"] != ":memory:":
    Path(DATABASES["default"]["NAME"]).parent.mkdir(parents=True, exist_ok=True)
# UltraVerify's tables name an account by its number, without a foreign key,
# so they can live in a database of their own (verify/db.py): a break-in at
# the shop's then reaches none of them. Unset, they are in the one above.
# Choose before the first check is made; moving them later is a dump and a load.
VERIFY_DB = env("VERIFY_DB")
if VERIFY_DB:
    DATABASES["verify"] = database_from_url(VERIFY_DB)
    DATABASE_ROUTERS = ["ultrastore_portal.verify.db.Router"]
DEFAULT_AUTO_FIELD = "django.db.models.BigAutoField"

AUTH_USER_MODEL = "accounts.User"
# Leaving an account (accounts/closure.py): the days a closed account is
# kept, in which its owner can reactivate it, and the days a deletion that
# was asked for waits, in which its owner can take it back. Then it is erased.
ACCOUNT_CLOSED_DAYS = int(env("ACCOUNT_CLOSED_DAYS", "365"))
ACCOUNT_DELETION_GRACE_DAYS = int(env("ACCOUNT_DELETION_GRACE_DAYS", "90"))
if ACCOUNT_CLOSED_DAYS < 1 or ACCOUNT_DELETION_GRACE_DAYS < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_ACCOUNT_CLOSED_DAYS and ULTRASTORE_PORTAL_ACCOUNT_DELETION_GRACE_DAYS are at least one day")
LOGIN_URL = "account:signin"
LOGIN_REDIRECT_URL = "console:home"
LOGOUT_REDIRECT_URL = "store:home"
# A password is 8 to 64 characters - characters of Unicode text, not bytes
# (accounts/validators.py). The two numbers are named once, here: the forms
# say them and the validators check them.
PASSWORD_MIN_LENGTH = 8
PASSWORD_MAX_LENGTH = 64
AUTH_PASSWORD_VALIDATORS = [
    {"NAME": "django.contrib.auth.password_validation.UserAttributeSimilarityValidator"},
    {"NAME": "django.contrib.auth.password_validation.MinimumLengthValidator", "OPTIONS": {"min_length": PASSWORD_MIN_LENGTH}},
    {"NAME": "ultrastore_portal.accounts.validators.MaximumLengthValidator", "OPTIONS": {"max_length": PASSWORD_MAX_LENGTH}},
    {"NAME": "django.contrib.auth.password_validation.CommonPasswordValidator"},
    {"NAME": "django.contrib.auth.password_validation.NumericPasswordValidator"},
]
# A mailed link (the address proven, a password reset) is good this long.
PASSWORD_RESET_TIMEOUT = 2 * 24 * 3600

# Signing in for other services (identity/, OpenID Connect). The key the
# identity tokens are signed with: a PEM file (an RSA key, 2048 bits or
# more), or unset - one is made on first use and kept in the database. The
# secret a person's subject is derived with: unset, made once and kept in
# the database; it must never change. Then how long each thing lasts, in
# seconds: the code, the access token, the identity token, a refresh token
# that is not used.
OIDC_KEY_FILE = env("OIDC_KEY_FILE")
OIDC_SUBJECT_SECRET = env("OIDC_SUBJECT_SECRET")
OIDC_CODE_TTL = int(env("OIDC_CODE_TTL", "120"))
OIDC_ACCESS_TOKEN_TTL = int(env("OIDC_ACCESS_TOKEN_TTL", "3600"))
OIDC_ID_TOKEN_TTL = int(env("OIDC_ID_TOKEN_TTL", "3600"))
OIDC_REFRESH_TOKEN_TTL = int(env("OIDC_REFRESH_TOKEN_TTL", str(90 * 24 * 3600)))

# Recovery keys (identity/recovery.py): the half of a key an application
# leaves with the account is kept sealed with this key - 32 bytes as 64 hex
# digits (python3 -c "import secrets; print(secrets.token_hex(32))"). It is
# in no database, so a copy of the database alone opens nothing; lose it and
# every recovery key kept so far is lost with it. Unset, no recovery key is
# kept or released (503 not_configured). Then how long a mailed code is
# good, in minutes, and how many an account is sent in a day.
ESCROW_KEY = env("ESCROW_KEY").lower()
if ESCROW_KEY:
    try:
        if len(bytes.fromhex(ESCROW_KEY)) != 32:
            raise ValueError
    except ValueError:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_ESCROW_KEY is 32 bytes as 64 hex digits") from None
RECOVERY_CODE_MINUTES = int(env("RECOVERY_CODE_MINUTES", "10"))
RECOVERY_CODES_PER_DAY = int(env("RECOVERY_CODES_PER_DAY", "5"))
if RECOVERY_CODE_MINUTES < 1 or RECOVERY_CODES_PER_DAY < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_RECOVERY_CODE_MINUTES and ULTRASTORE_PORTAL_RECOVERY_CODES_PER_DAY are at least 1")
# UltraShield at the account's doors (accounts/shield.py): making an account,
# the confirmation link again, a new password. So many mails to one address in
# a day; so many requests free for one network in an hour, then a puzzle
# ("auto"; "always": every request; "off": none) that starts at
# ACCOUNT_PUZZLE_BITS and gets a bit harder each time the network's requests
# double; and no more than ACCOUNT_REQUESTS_MOST_PER_HOUR for one network.
ACCOUNT_PUZZLE = env("ACCOUNT_PUZZLE", "auto").strip().lower()
ACCOUNT_MAILS_PER_ADDRESS_PER_DAY = int(env("ACCOUNT_MAILS_PER_ADDRESS_PER_DAY", "5"))
ACCOUNT_REQUESTS_FREE_PER_HOUR = int(env("ACCOUNT_REQUESTS_FREE_PER_HOUR", "5"))
ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL = int(env("ACCOUNT_REQUESTS_FREE_PER_HOUR_TOTAL", "300"))
ACCOUNT_REQUESTS_MOST_PER_HOUR = int(env("ACCOUNT_REQUESTS_MOST_PER_HOUR", "60"))
ACCOUNT_PUZZLE_BITS = int(env("ACCOUNT_PUZZLE_BITS", "18"))
ACCOUNT_PUZZLE_MAX_BITS = int(env("ACCOUNT_PUZZLE_MAX_BITS", "24"))
# Signing in (accounts/shield.py): tries in a quarter of an hour for one network
# at one account; wrong passwords an account may have had in an hour, from
# anywhere, before every further try costs the puzzle; the same for one
# network, whichever accounts; and where that network is refused for the hour.
SIGNIN_TRIES = int(env("SIGNIN_TRIES", "10"))
SIGNIN_FREE_FAILURES = int(env("SIGNIN_FREE_FAILURES", "5"))
SIGNIN_NETWORK_FREE_FAILURES = int(env("SIGNIN_NETWORK_FREE_FAILURES", "20"))
SIGNIN_NETWORK_MOST_FAILURES = int(env("SIGNIN_NETWORK_MOST_FAILURES", "200"))
if SIGNIN_TRIES < 1 or SIGNIN_FREE_FAILURES < 1 or SIGNIN_NETWORK_FREE_FAILURES < 1 or SIGNIN_NETWORK_MOST_FAILURES < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_SIGNIN_TRIES, _SIGNIN_FREE_FAILURES, _SIGNIN_NETWORK_FREE_FAILURES and "
                               "_SIGNIN_NETWORK_MOST_FAILURES are at least 1")
if ACCOUNT_PUZZLE not in ("auto", "always", "off"):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_ACCOUNT_PUZZLE is auto, always or off")
if (ACCOUNT_MAILS_PER_ADDRESS_PER_DAY < 1 or ACCOUNT_REQUESTS_MOST_PER_HOUR < 1 or ACCOUNT_REQUESTS_FREE_PER_HOUR < 0
        or not 1 <= ACCOUNT_PUZZLE_BITS <= ACCOUNT_PUZZLE_MAX_BITS <= 32):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_ACCOUNT_MAILS_PER_ADDRESS_PER_DAY and _ACCOUNT_REQUESTS_MOST_PER_HOUR are at least 1, "
                               "_ACCOUNT_PUZZLE_BITS from 1 to _ACCOUNT_PUZZLE_MAX_BITS, which is 32 at most")

# UltraVerify's key (verify/seal.py): 32 bytes as 64 hex digits, its own and
# not the escrow key. The name and the birthday of a checked person are
# sealed with it, and so is every paper sent in for a decision. It is in no
# database and belongs in no backup of one; lost, no sealed field opens again
# and the persons are checked anew. Unset, no person can be checked and no
# paper sent; everything else works.
VERIFY_KEY = env("VERIFY_KEY").lower()
if VERIFY_KEY:
    try:
        if len(bytes.fromhex(VERIFY_KEY)) != 32:
            raise ValueError
    except ValueError:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_KEY is 32 bytes as 64 hex digits") from None
    if VERIFY_KEY == ESCROW_KEY:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_KEY is a key of its own, not ULTRASTORE_PORTAL_ESCROW_KEY")
# The EU's service that says whether a VAT id is valid (verify/methods/vies.py).
# With SELLER_VAT_ID set it is asked in that name and answers with a number
# that proves the question.
VERIFY_VIES_URL = env("VERIFY_VIES_URL", "https://ec.europa.eu/taxation_customs/vies/rest-api/check-vat-number")
if not VERIFY_VIES_URL.startswith("https://"):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_VIES_URL begins with https://")
# The months a publisher that was there before UltraVerify was switched on has
# to get verified in; new ones are before they are approved.
VERIFY_PUBLISHER_MONTHS = int(env("VERIFY_PUBLISHER_MONTHS", "6"))
if VERIFY_PUBLISHER_MONTHS < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_VERIFY_PUBLISHER_MONTHS is at least 1")

LANGUAGE_CODE = "en"
TIME_ZONE = "UTC"
USE_I18N = True
USE_TZ = True

# What the portal keeps on disk, all under one folder:
#   media/     icons and screenshots, public (/media/)
#   packages/  every uploaded package under its hash - never served directly
#   public/    the publish folder, laid out as the web server's document
#              root: v1/catalog.json, its signature, and the packages of
#              published releases (v1/packages/, v1/restricted/)
#   static/    collectstatic's output (/static/)
#   feedback/  the attachments of feedback items under their hash - never
#              served directly
#   verify/    the papers sent to UltraVerify, encrypted, each with a key of
#              its own, until they are decided on - never served directly
DATA_DIR = Path(env("DATA_DIR", str(BASE_DIR / "var")))
MEDIA_ROOT = DATA_DIR / "media"
MEDIA_URL = "/media/"
PACKAGE_DIR = DATA_DIR / "packages"
PUBLISH_DIR = DATA_DIR / "public"
STATIC_ROOT = DATA_DIR / "static"
STATIC_URL = "/static/"
STATICFILES_DIRS = [PACKAGE_DIR_ / "static"]
FEEDBACK_DIR = DATA_DIR / "feedback"
VERIFY_DIR = DATA_DIR / "verify"

MAX_PACKAGE_MB = int(env("MAX_PACKAGE_MB", "512"))
MAX_IMAGE_MB = int(env("MAX_IMAGE_MB", "8"))
# The largest picture published (store/pictures.py): a screenshot's and a
# shop picture's detail view is fitted into this box; the upload itself is
# never served.
MAX_PICTURE_WIDTH = int(env("MAX_PICTURE_WIDTH", "1920"))
MAX_PICTURE_HEIGHT = int(env("MAX_PICTURE_HEIGHT", "1440"))
MAX_SCREENSHOTS = int(env("MAX_SCREENSHOTS", "8"))
# Requests carrying no file stay small; an upload is streamed to disk.
DATA_UPLOAD_MAX_MEMORY_SIZE = 2 * 1024 * 1024
FILE_UPLOAD_MAX_MEMORY_SIZE = 2 * 1024 * 1024
FILE_UPLOAD_TEMP_DIR = None

# The catalog (store/catalog.py): the operator's Ed25519 seed (32 bytes,
# hex; empty: one is made on the first publish and kept in the database),
# more keys for trusted_keys (a key being rotated in), and the sequence the
# portal counts on from when it takes over the address a catalog was already
# published at.
SIGNING_SEED = env("SIGNING_SEED")
TRUSTED_KEYS = env_list("TRUSTED_KEYS")
SEQUENCE_FLOOR = int(env("SEQUENCE_FLOOR", "0"))


def _under_root(name: str) -> str:
    """The root plus the path the setting names ('/get'); '' when unset."""
    value = env(name)
    if not value:
        return ""
    if not value.startswith("/") or value.startswith("//") or "://" in value:
        raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_{name} is a path under the store's root (/get), not a URL: {value}")
    return BASE_URL + value.rstrip("/")


# Everything the catalog names lives under the one root, and all of it is
# the portal's own: the catalog (<root>/v1/catalog.json, the packages beside
# it), the app pages, the reports (<root>/v1/reports), the checkout
# (<root>/v1/checkout). The portal replaces the earlier store services and
# names none of them.
CATALOG_URL = BASE_URL + "/v1"
MARKET_URL = BASE_URL

# Buying (billing/services.py). The provider the store sells through:
# "stripe", "skrill" (Skrill Quick Checkout, Paysafe), "test" (a button in
# the provider's place - a developer's machine and the tests only), or empty:
# the store sells nothing, shows the prices and names no payment service in
# the catalog. An order keeps the provider it was paid through: the settings
# of one the store sold through before stay while its subscriptions run.
PAYMENT_PROVIDER = env("PAYMENT_PROVIDER").lower()
if PAYMENT_PROVIDER not in ("", "stripe", "skrill", "test"):
    raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_PAYMENT_PROVIDER is stripe, skrill, test or empty: {PAYMENT_PROVIDER}")
if PAYMENT_PROVIDER == "test" and not (DEBUG or RUNNING_TESTS):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_PAYMENT_PROVIDER=test sells for nothing: it runs only with ULTRASTORE_PORTAL_DEBUG=1")
# The Stripe account: the secret key - a restricted key is better, with the
# rights README.md names - and the signing secret of the webhook endpoint
# <root>/v1/stripe/webhook (whsec_...).
STRIPE_SECRET_KEY = env("STRIPE_SECRET_KEY")
STRIPE_WEBHOOK_SECRET = env("STRIPE_WEBHOOK_SECRET")
STRIPE_API_URL = env("STRIPE_API_URL", "https://api.stripe.com")
if STRIPE_SECRET_KEY and not STRIPE_SECRET_KEY.startswith(("sk_", "rk_")):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_STRIPE_SECRET_KEY is not a secret key: it begins with sk_ or rk_")
# The Skrill merchant account: where the money goes, the secret word the
# status reports are signed with, the merchant id, and the API password for
# refunds and for ending a recurring payment (the merchant portal, Developer
# settings).
SKRILL_PAY_TO_EMAIL = env("SKRILL_PAY_TO_EMAIL")
SKRILL_SECRET_WORD = env("SKRILL_SECRET_WORD")
SKRILL_MERCHANT_ID = env("SKRILL_MERCHANT_ID")
SKRILL_API_PASSWORD = env("SKRILL_API_PASSWORD")
SKRILL_PAY_URL = env("SKRILL_PAY_URL", "https://pay.skrill.com")
SKRILL_API_URL = env("SKRILL_API_URL", "https://www.skrill.com/app")
# The licence key's seed (32 bytes, hex; empty: made on the first sale and
# kept in the database), the days a subscription's licence outlasts its paid
# period while the provider retries a failed renewal, and the secret and the
# lifetime of a buyer's download link (nginx secure_link_md5 on
# /v1/restricted/, deploy/nginx.conf - the same secret there).
LICENCE_SEED = env("LICENCE_SEED")
GRACE_DAYS = int(env("GRACE_DAYS", "7"))
RESTRICTED_SECRET = env("RESTRICTED_SECRET") or ("development-only-link-secret" if (DEBUG or RUNNING_TESTS) else "")
RESTRICTED_TTL = int(env("RESTRICTED_TTL", "600"))
# The object storage the accounts' files are kept in (storage/objects.py):
# a bucket behind the S3 API. For Cloudflare R2 the endpoint is
# https://<account id>.eu.r2.cloudflarestorage.com for a bucket that is held
# in the European Union (without ".eu" for one that is not), the region is
# "auto", and the key is an R2 API token for this one bucket with the right
# to read and write objects. Until the four are set there is no cloud
# storage, and none is offered.
STORAGE_ENDPOINT = env("STORAGE_ENDPOINT").rstrip("/")
STORAGE_BUCKET = env("STORAGE_BUCKET")
STORAGE_REGION = env("STORAGE_REGION", "auto")
STORAGE_ACCESS_KEY_ID = env("STORAGE_ACCESS_KEY_ID")
STORAGE_SECRET_ACCESS_KEY = env("STORAGE_SECRET_ACCESS_KEY")
if STORAGE_ENDPOINT:
    _storage = urlsplit(STORAGE_ENDPOINT)
    if _storage.path or _storage.query or not _storage.netloc or "@" in _storage.netloc:
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_STORAGE_ENDPOINT is an address alone (https://<account id>.eu.r2.cloudflarestorage.com), "
                                   "without the bucket: that is ULTRASTORE_PORTAL_STORAGE_BUCKET")
    if _storage.scheme != "https" and not (_storage.scheme == "http" and _storage.hostname == "127.0.0.1" and (DEBUG or RUNNING_TESTS)):
        raise ImproperlyConfigured("ULTRASTORE_PORTAL_STORAGE_ENDPOINT begins with https://")
# The store's fee: the percentage of what a buyer pays that the store keeps;
# the rest is the publisher's share (billing/split.py). Written on each
# payment when the money moves, so changing it here changes later sales only.
try:
    STORE_FEE_PERCENT = Decimal(env("STORE_FEE_PERCENT", "15"))
except InvalidOperation as error:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_STORE_FEE_PERCENT is a number of percent, such as 15") from error
if not STORE_FEE_PERCENT.is_finite() or not 0 <= STORE_FEE_PERCENT < 100 or STORE_FEE_PERCENT != STORE_FEE_PERCENT.quantize(Decimal("0.01")):
    raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_STORE_FEE_PERCENT is from 0 to under 100, with at most two decimals: {STORE_FEE_PERCENT}")
# Tax (billing/tax.py). The store is the seller: its name, its address
# (lines separated by "|"), its VAT id and its country (ISO 3166-1) stand on
# every invoice. Until all four are set no tax is reckoned and no invoice
# written. INVOICE_PREFIX goes before the year and the running number.
SELLER_NAME = env("SELLER_NAME")
SELLER_ADDRESS = env("SELLER_ADDRESS").replace("|", "\n")
SELLER_VAT_ID = env("SELLER_VAT_ID")
SELLER_COUNTRY = env("SELLER_COUNTRY").upper()
if SELLER_COUNTRY and (len(SELLER_COUNTRY) != 2 or not SELLER_COUNTRY.isalpha()):
    raise ImproperlyConfigured(f"ULTRASTORE_PORTAL_SELLER_COUNTRY is a two-letter country code, such as DE: {SELLER_COUNTRY}")
INVOICE_PREFIX = env("INVOICE_PREFIX", "")
# Payouts (billing/payouts.py): the days a sale waits before its share can
# be paid out - the time in which it is most likely given back - and the
# least a payout is made for; a smaller sum is carried to the next.
PAYOUT_HOLD_DAYS = int(env("PAYOUT_HOLD_DAYS", "30"))
try:
    PAYOUT_MINIMUM = Decimal(env("PAYOUT_MINIMUM", "0.01"))
except InvalidOperation as error:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_PAYOUT_MINIMUM is an amount, such as 25.00") from error
if PAYOUT_HOLD_DAYS < 0 or not PAYOUT_MINIMUM.is_finite() or PAYOUT_MINIMUM < Decimal("0.01"):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_PAYOUT_HOLD_DAYS is zero or more, ULTRASTORE_PORTAL_PAYOUT_MINIMUM at least 0.01")
# Of the marketplace's goods these days, and an affiliate's until a commission
# is approved, count from the delivery (billing/parcels.py). A parcel its
# seller never marks delivered counts as delivered this many days after it was
# sent. One that is not marked sent earns nobody anything yet.
DELIVERY_ASSUMED_DAYS = int(env("DELIVERY_ASSUMED_DAYS", "30"))
if DELIVERY_ASSUMED_DAYS < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_DELIVERY_ASSUMED_DAYS is zero or more")
# A seller is reminded of a parcel that is not marked sent this many days after
# it was paid, and every week from then on (shops/selling.py). 0: never.
SHIP_REMINDER_DAYS = int(env("SHIP_REMINDER_DAYS", "3"))
if SHIP_REMINDER_DAYS < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_SHIP_REMINDER_DAYS is zero or more")
# Whoever is paid - a publisher, an affiliate - and changes where the money
# goes gets no payout for this many days (billing/paid_to.py): the time to
# notice that it was somebody else. 0: payouts do not wait.
PAYOUT_DETAILS_HOLD_DAYS = int(env("PAYOUT_DETAILS_HOLD_DAYS", "7"))
if not 0 <= PAYOUT_DETAILS_HOLD_DAYS <= 60:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_PAYOUT_DETAILS_HOLD_DAYS is from 0 to 60")
# Where a visitor without the native store gets it (the app page's link): a
# path under the root as well.
STORE_DOWNLOAD_URL = _under_root("STORE_DOWNLOAD_PATH")

# Advertising (promote/, UltraAds): sponsored listings in the store. Off
# unless switched on: with it off there is no Promote button, no page of it
# and no advertisement anywhere. Paying into an advertising balance is a
# second switch, off until the store writes tax invoices: until then a
# balance comes from the operator's vouchers. One currency for balances.
PROMOTE = env("PROMOTE", "0") == "1"
PROMOTE_TOPUPS = env("PROMOTE_TOPUPS", "0") == "1"
PROMOTE_CURRENCY = (env("PROMOTE_CURRENCY") or "EUR").upper()

# Mail: smtp://user:password@host:587 or smtps://...:465; empty prints the
# mail to the log, which is what a developer's machine wants.
DEFAULT_FROM_EMAIL = env("MAIL_FROM", "UltraStore <noreply@localhost>")
SERVER_EMAIL = DEFAULT_FROM_EMAIL
# Where a person writes who does not agree with something, or has a question:
# named where the portal tells them of a decision about their account.
SUPPORT_EMAIL = env("SUPPORT_EMAIL", "support@ultraos.eu") or "support@ultraos.eu"
# The mailboxes that are read for the team (feedback/mailboxes.py), each by
# the name of what it is for. The answers go out by SMTP_URL, from the
# mailbox's own address.
MAILBOXES = {name: mailbox_from_url(name, url) for name in ("support", "abuse", "dsa", "privacy", "security") if (url := env(f"MAILBOX_{name.upper()}"))}
_smtp = env("SMTP_URL")
if _smtp:
    _mail = urlsplit(_smtp)
    EMAIL_BACKEND = "django.core.mail.backends.smtp.EmailBackend"
    EMAIL_HOST = _mail.hostname or "localhost"
    EMAIL_PORT = _mail.port or (465 if _mail.scheme == "smtps" else 587)
    EMAIL_HOST_USER = unquote(_mail.username or "")
    EMAIL_HOST_PASSWORD = unquote(_mail.password or "")
    EMAIL_USE_SSL = _mail.scheme == "smtps"
    EMAIL_USE_TLS = _mail.scheme == "smtp" and EMAIL_PORT != 25
    EMAIL_TIMEOUT = 20
elif RUNNING_TESTS:
    EMAIL_BACKEND = "django.core.mail.backends.locmem.EmailBackend"
else:
    EMAIL_BACKEND = "django.core.mail.backends.console.EmailBackend"

# A message's level as the Bootstrap alert that shows it (templates/_messages.html).
MESSAGE_TAGS = {10: "secondary", 20: "primary", 25: "success", 30: "warning", 40: "danger"}

CACHES = {"default": {"BACKEND": "django.core.cache.backends.locmem.LocMemCache"}}

LOGGING = {
    "version": 1,
    "disable_existing_loggers": False,
    "handlers": {"console": {"class": "logging.StreamHandler"}},
    "root": {"handlers": ["console"], "level": env("LOG_LEVEL", "INFO")},
}

# Affiliates (affiliates/, UltraAffiliates phase 1): off unless switched on.
# The base commission in percent of the net price, out of the store's fee;
# the superaffiliate's share of an affiliate's commission; the days a link
# counts; the days a commission waits before it is approved. A text message
# (the code that proves an affiliate's phone number) goes through BudgetSMS
# (texts.py); without its account the operator confirms the
# number at the review.
AFFILIATES = env("AFFILIATES", "0") == "1"
try:
    AFFILIATE_BASE_PERCENT = Decimal(env("AFFILIATE_BASE_PERCENT", "5"))
    AFFILIATE_SUPER_PERCENT = Decimal(env("AFFILIATE_SUPER_PERCENT", "10"))
except InvalidOperation as error:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_BASE_PERCENT and _SUPER_PERCENT are numbers of percent") from error
# The project's own products earn an affiliate more, on every sale: the
# publishers they are sold by, and the percent of the net price in all for
# their software and for their hardware (the marketplace's goods). The base is
# part of it; the rest comes out of that publisher's proceeds, as a boost does.
AFFILIATE_OWN_PUBLISHERS = [slug.strip() for slug in env("AFFILIATE_OWN_PUBLISHERS", "ultra-os-project").split(",") if slug.strip()]
try:
    AFFILIATE_OWN_SOFTWARE_PERCENT = Decimal(env("AFFILIATE_OWN_SOFTWARE_PERCENT", "30"))
    AFFILIATE_OWN_HARDWARE_PERCENT = Decimal(env("AFFILIATE_OWN_HARDWARE_PERCENT", "10"))
except InvalidOperation as error:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_OWN_SOFTWARE_PERCENT and _OWN_HARDWARE_PERCENT are numbers of percent") from error
if not all(0 <= percent <= 50 for percent in (AFFILIATE_OWN_SOFTWARE_PERCENT, AFFILIATE_OWN_HARDWARE_PERCENT)):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_OWN_SOFTWARE_PERCENT and _OWN_HARDWARE_PERCENT are from 0 to 50")
AFFILIATE_LINK_DAYS = int(env("AFFILIATE_LINK_DAYS", "90"))
AFFILIATE_APPROVAL_DAYS = int(env("AFFILIATE_APPROVAL_DAYS", "30"))
# The binding (phase 2): a customer who has paid for nothing for more than
# these months, and pays within these days of following another affiliate's
# link, is won back by that affiliate.
AFFILIATE_WINBACK_MONTHS = int(env("AFFILIATE_WINBACK_MONTHS", "6"))
AFFILIATE_WINBACK_DAYS = int(env("AFFILIATE_WINBACK_DAYS", "14"))
if AFFILIATE_WINBACK_MONTHS < 1 or AFFILIATE_WINBACK_DAYS < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_WINBACK_MONTHS and _WINBACK_DAYS are at least 1")
# The money (phase 3): of every approved commission this many percent are
# held back for this many months from the sale, against a refund or a
# chargeback that comes late; a balance under the minimum is carried to the
# next month's payout.
try:
    AFFILIATE_HOLDBACK_PERCENT = Decimal(env("AFFILIATE_HOLDBACK_PERCENT", "5"))
    AFFILIATE_PAYOUT_MINIMUM = Decimal(env("AFFILIATE_PAYOUT_MINIMUM", "25.00"))
except InvalidOperation as error:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_HOLDBACK_PERCENT and _PAYOUT_MINIMUM are numbers") from error
AFFILIATE_HOLDBACK_MONTHS = int(env("AFFILIATE_HOLDBACK_MONTHS", "6"))
if not 0 <= AFFILIATE_HOLDBACK_PERCENT <= 50 or AFFILIATE_HOLDBACK_MONTHS < 1 or AFFILIATE_PAYOUT_MINIMUM < Decimal("0.01"):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_HOLDBACK_PERCENT is from 0 to 50, _HOLDBACK_MONTHS at least 1, _PAYOUT_MINIMUM 0.01 or more")
if not 0 <= AFFILIATE_BASE_PERCENT <= STORE_FEE_PERCENT:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_BASE_PERCENT comes out of the store's fee: from 0 to ULTRASTORE_PORTAL_STORE_FEE_PERCENT")
if not 0 <= AFFILIATE_SUPER_PERCENT <= 50 or AFFILIATE_LINK_DAYS < 1 or AFFILIATE_APPROVAL_DAYS < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_SUPER_PERCENT is from 0 to 50, _LINK_DAYS at least 1, _APPROVAL_DAYS zero or more")
BUDGETSMS_USERNAME = env("BUDGETSMS_USERNAME")
BUDGETSMS_USERID = env("BUDGETSMS_USERID")
BUDGETSMS_HANDLE = env("BUDGETSMS_HANDLE")
BUDGETSMS_FROM = env("BUDGETSMS_FROM") or "UltraStore"
# Every text is the operator's money (affiliates/services.py, _count_text):
# so many to one number in a day whoever asks, so many for one affiliate in
# thirty days, and all of 24 hours together - past which the store sends none
# and tells TEXTS_ALERT_EMAIL, once a day. TEXTS_PER_DAY is the bill's upper
# bound; 0 sends none.
AFFILIATE_TEXTS_PER_NUMBER_PER_DAY = int(env("AFFILIATE_TEXTS_PER_NUMBER_PER_DAY", "3"))
AFFILIATE_TEXTS_PER_MONTH = int(env("AFFILIATE_TEXTS_PER_MONTH", "10"))
TEXTS_PER_DAY = int(env("TEXTS_PER_DAY", "100"))
TEXTS_ALERT_EMAIL = env("TEXTS_ALERT_EMAIL")
if AFFILIATE_TEXTS_PER_NUMBER_PER_DAY < 1 or AFFILIATE_TEXTS_PER_MONTH < 1 or TEXTS_PER_DAY < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_AFFILIATE_TEXTS_PER_NUMBER_PER_DAY and _AFFILIATE_TEXTS_PER_MONTH are at least 1, _TEXTS_PER_DAY zero or more")
if any((BUDGETSMS_USERNAME, BUDGETSMS_USERID, BUDGETSMS_HANDLE)) and not all((BUDGETSMS_USERNAME, BUDGETSMS_USERID, BUDGETSMS_HANDLE)):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_BUDGETSMS_USERNAME, _USERID and _HANDLE belong together: set all three, or none")
if not re.fullmatch(r"[A-Za-z0-9]{1,11}|[0-9]{1,16}", BUDGETSMS_FROM):
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_BUDGETSMS_FROM is up to 11 letters and digits, or up to 16 digits")

# The team's applications (accounts/operators.py): how long an operator's
# sign-in at one of them lasts.
OPERATOR_SESSION_HOURS = int(env("OPERATOR_SESSION_HOURS", "12"))
if OPERATOR_SESSION_HOURS < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_OPERATOR_SESSION_HOURS is at least 1")
# Every operator needs two-factor sign-in: so many days after they became one
# (and after the day this was installed, for those who were). Then the
# operator's pages and the team's applications open nothing until it is on.
OPERATOR_TWO_FACTOR_DAYS = int(env("OPERATOR_TWO_FACTOR_DAYS", "14"))
if OPERATOR_TWO_FACTOR_DAYS < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_OPERATOR_TWO_FACTOR_DAYS is 0 or more")

# How much an operator who helps people gives back on one order alone, in
# euros; above it somebody who manages the money decides (billing/refunds.py).
SUPPORT_REFUND_LIMIT = Decimal(env("SUPPORT_REFUND_LIMIT", "50"))
if not SUPPORT_REFUND_LIMIT.is_finite() or SUPPORT_REFUND_LIMIT < 0:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_SUPPORT_REFUND_LIMIT is an amount in euros, 0 or more")

# How long a conversation of Help is kept after it was solved
# (feedback/conversations.py): then its words, its files and the address go.
HELP_KEEP_DAYS = int(env("HELP_KEEP_DAYS", "730"))
if HELP_KEEP_DAYS < 31:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_HELP_KEEP_DAYS is at least 31: a solved one can be opened again for 30")

# The feedback board (feedback/, UltraFeedback), under <root>/feedback/. The
# team is the portal's operators, signed in (accounts/operators.py); the
# static token, when one is set, is an admin with no person behind it - for
# a script. Then the largest attachment taken and how many an item may
# carry, and what one person may write in an hour.
FEEDBACK_STAFF_TOKEN = env("FEEDBACK_STAFF_TOKEN")
FEEDBACK_MAX_ATTACHMENT_MB = int(env("FEEDBACK_MAX_ATTACHMENT_MB", "10"))
FEEDBACK_MAX_ATTACHMENTS = int(env("FEEDBACK_MAX_ATTACHMENTS", "8"))
FEEDBACK_ITEMS_PER_HOUR = int(env("FEEDBACK_ITEMS_PER_HOUR", "20"))
FEEDBACK_COMMENTS_PER_HOUR = int(env("FEEDBACK_COMMENTS_PER_HOUR", "60"))
if min(FEEDBACK_MAX_ATTACHMENT_MB, FEEDBACK_MAX_ATTACHMENTS, FEEDBACK_ITEMS_PER_HOUR, FEEDBACK_COMMENTS_PER_HOUR) < 1:
    raise ImproperlyConfigured("ULTRASTORE_PORTAL_FEEDBACK_MAX_ATTACHMENT_MB, _MAX_ATTACHMENTS, _ITEMS_PER_HOUR and _COMMENTS_PER_HOUR are at least 1")
