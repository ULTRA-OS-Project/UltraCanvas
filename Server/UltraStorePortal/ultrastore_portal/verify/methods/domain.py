"""An internet domain, by a file on its website:
https://<domain>/.well-known/ultraverify.txt with the line this portal gave
the organisation. Whoever can put it there runs the site. (Not a DNS record:
Python reads those only with another library.)

The address is one a stranger typed, so the portal is careful where it goes:
https on port 443 only, no redirect followed, the name looked up once and
only an address of the public internet connected to - the one that was
checked, so that the name cannot point elsewhere a moment later - no more than
a few lines read, and after SECONDS it is over: a site that answers a byte at a
time does not hold a worker of the portal.

Version: 0.1.0
"""

from __future__ import annotations

import http.client
import ipaddress
import logging
import re
import socket
import ssl
import threading
from contextlib import suppress

from django.conf import settings
from django.utils import timezone

from .. import constants
from ..models import Proof
from .base import Answer, Method, months_from

log = logging.getLogger(__name__)

PATH = "/.well-known/ultraverify.txt"
SECONDS = 10   # for all of it: the connection, the certificate, the answer
NAT64 = ipaddress.ip_network("64:ff9b::/96")   # an IPv4 address in the last four bytes
MOST = 4096
LABEL = re.compile(r"(?!-)[a-z0-9-]{1,63}(?<!-)")


class NotReached(Exception):
    """Its words are for the person who asked."""


def clean(value: str) -> str:
    """A domain as it is kept - lower case, in ASCII, without https:// and
    www. - or "" when it is none."""
    value = (value or "").strip().lower()
    value = re.sub(r"^https?://", "", value).split("/", 1)[0].rstrip(".")
    if value.startswith("www."):
        value = value[4:]
    try:
        value = value.encode("idna").decode()
    except UnicodeError:
        return ""
    labels = value.split(".")
    if len(value) > 253 or len(labels) < 2 or not all(LABEL.fullmatch(label) for label in labels) or labels[-1].isdigit():
        return ""
    return value


def shown(domain: str) -> str:
    """A domain as people write it."""
    try:
        return domain.encode().decode("idna")
    except UnicodeError:
        return domain


def line(organisation) -> str:
    """What the file has to say."""
    return f"ultraverify={organisation.domain_token}"


def is_public(address: str) -> bool:
    ip = ipaddress.ip_address(address.split("%", 1)[0])
    if ip in NAT64:
        ip = ipaddress.IPv4Address(int(ip) & 0xFFFFFFFF)
    return ip.is_global and not ip.is_multicast


def address_of(host: str) -> str:
    """The public address of a host, looked up now."""
    try:
        found = {row[4][0] for row in socket.getaddrinfo(host, 443, type=socket.SOCK_STREAM)}
    except (OSError, UnicodeError) as error:
        raise NotReached(f"{shown(host)} has no address in the internet.") from error
    # Every one of them: a name that points inside as well is not one to connect to.
    if not found or not all(is_public(address) for address in found):
        raise NotReached(f"{shown(host)} does not point to a public address.")
    return sorted(found, key=lambda address: (":" in address, address))[0]


def read(host: str, address: str, port: int = 443, context: ssl.SSLContext | None = None) -> str:
    """The file of a host, from this one address of it. The socket's own
    timeout begins anew with every byte; the clock beside it does not."""
    connection = http.client.HTTPSConnection(host, port, timeout=SECONDS)
    over = threading.Event()
    clock = None
    try:
        plain = socket.create_connection((address, port), timeout=SECONDS)
        try:
            secure = (context or ssl.create_default_context()).wrap_socket(plain, server_hostname=host, do_handshake_on_connect=False)
        except BaseException:
            plain.close()
            raise
        connection.sock = secure

        def stop() -> None:
            over.set()
            with suppress(OSError):
                socket.socket.shutdown(secure, socket.SHUT_RDWR)   # whoever reads from it gets an end now

        clock = threading.Timer(SECONDS, stop)
        clock.daemon = True
        clock.start()
        secure.do_handshake()
        connection.request("GET", PATH, headers={"User-Agent": "UltraVerify", "Accept": "text/plain", "Connection": "close"})
        answer = connection.getresponse()
        if answer.status != 200:
            raise NotReached(f"https://{shown(host)}{PATH} answered {answer.status}.")
        text = answer.read(MOST).decode("utf-8", "replace")
        if over.is_set():
            raise NotReached(f"https://{shown(host)}{PATH} took too long to answer.")
        return text
    except ssl.SSLCertVerificationError as error:
        raise NotReached(f"https://{shown(host)} has no certificate a browser would accept.") from error
    except (OSError, http.client.HTTPException, ValueError) as error:
        raise NotReached(f"https://{shown(host)}{PATH} {'took too long to answer' if over.is_set() else 'could not be read'}.") from error
    finally:
        if clock is not None:
            clock.cancel()
        connection.close()


def fetch(host: str) -> str:
    return read(host, address_of(host))


class DomainMethod(Method):
    key, name, gives = "domain", "A file on the website", Proof.DOMAIN

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        domain, wanted = organisation.domain, line(organisation)
        if not domain:
            return Answer(False, "Name the domain first.")
        if domain in {(settings.BASE_URL.split("://", 1)[-1]).split(":")[0]}:
            return Answer(False, "That is our own domain.")
        said, reached = "", False
        for host in (domain, "www." + domain):   # many sites answer on one of the two only
            try:
                text = fetch(host)
            except NotReached as refused:
                # Not which domain: a trader's can have their name in it.
                log.info("The file of organisation %s was not read: %s", organisation.public_id, type(refused.__cause__).__name__ if refused.__cause__ else "no 200")
                said = said or str(refused)
                continue
            reached = True
            if wanted in (row.strip() for row in text.splitlines()):
                return Answer(True, f"{shown(domain)} is yours: the file is there.", {"domain": domain},
                              until=months_from(timezone.localdate(), constants.DOMAIN_MONTHS))
        if reached:
            return Answer(False, f"The file is there, and the line {wanted} is not in it.")
        return Answer(None, said)

    def again(self, organisation) -> Answer | None:
        return self.answer({}, organisation=organisation)
