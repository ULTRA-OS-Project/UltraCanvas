"""The object storage the files are kept in: a bucket behind the S3 API,
Cloudflare R2 first.

**Why links.** The bucket's key is the portal's alone and never leaves this
machine. An application that wants to store or fetch a file gets a link for
that one file from the portal, signed for a few minutes, and exchanges the
file's bytes with the storage directly: the portal decides, and the traffic
goes past it.

**A link to store** is for one object of exactly the size that was agreed,
and good once: the size (`content-length`) and `if-none-match: *` are part
of what is signed, so a longer file and a second one under the same link
are refused by the storage. `problems` tries both against the real bucket.

**Which storage** is five settings (STORAGE_ENDPOINT, _BUCKET, _REGION,
_ACCESS_KEY_ID, _SECRET_ACCESS_KEY). Nothing here is Cloudflare's own: the
signature is AWS Signature Version 4 and the requests are PutObject,
GetObject, HeadObject, DeleteObjects and ListObjectsV2, which every
S3-compatible storage has. Another one is other settings - after the
objects were copied there.

The transport is a function the tests can replace; they run against a
stand-in on this machine (tests/s3_stand_in.py).

Version: 0.1.0
"""

from __future__ import annotations

import base64
import datetime as dt
import hashlib
import hmac
import http.client
import logging
import secrets
import urllib.error
import urllib.request
import xml.etree.ElementTree as ElementTree
from dataclasses import dataclass, field
from typing import Iterator
from urllib.parse import quote, urlsplit

from django.conf import settings

log = logging.getLogger(__name__)

PREFIX = "f/"                                # every object of the portal's lies under it
MAX_OBJECT = 5 * 1024 ** 3 - 5 * 1024 ** 2   # what R2 takes in one request: 5 MiB less than 5 GiB
DELETE_AT_ONCE = 1000                        # of the S3 API
TIMEOUT = 20


class ObjectsError(Exception):
    """The storage refused, or did not answer: the sentence for the log."""


@dataclass(frozen=True)
class Reply:
    status: int
    headers: dict[str, str] = field(default_factory=dict)   # the names in lower case
    body: bytes = b""


def http_call(method: str, url: str, headers: dict[str, str], body: bytes | None) -> Reply:
    request = urllib.request.Request(url, data=body, headers=headers, method=method)
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT) as answer:   # noqa: S310 - the storage's own address, from the settings
            return Reply(answer.status, {name.lower(): value for name, value in answer.headers.items()}, answer.read())
    except urllib.error.HTTPError as refused:   # a refusal is an answer too
        return Reply(refused.code, {name.lower(): value for name, value in refused.headers.items()}, refused.read())
    except (OSError, http.client.HTTPException) as failed:
        raise ObjectsError(f"The storage could not be reached: {failed}") from failed


call = http_call   # the tests can put another here


def _quoted(text: str, safe: str = "") -> str:
    return quote(text, safe=safe + "-_.~")


def _hmac(key: bytes, text: str) -> bytes:
    return hmac.new(key, text.encode(), hashlib.sha256).digest()


@dataclass(frozen=True)
class Link:
    """What an application needs for one request to the storage: it sends
    `headers` as they are, because they are signed."""

    method: str
    url: str
    seconds: int
    headers: dict[str, str] = field(default_factory=dict)


@dataclass(frozen=True)
class Stored:
    """An object as the storage lists it."""

    key: str
    size: int
    modified: dt.datetime


@dataclass(frozen=True)
class Bucket:
    endpoint: str
    name: str
    key_id: str
    secret: str
    region: str = "auto"

    # ------------------------------------------------------- the signature

    def _path(self, key: str) -> str:
        return "/" + _quoted(self.name) + ("/" + _quoted(key, "/") if key else "")

    def _sign(self, when: dt.datetime, method: str, key: str, query: dict[str, str], headers: dict[str, str], payload: str) -> str:
        """AWS Signature Version 4 of a request; `headers` are the signed ones, names in lower case."""
        names = sorted(headers)
        request = "\n".join([method, self._path(key), self._query(query), *(f"{name}:{headers[name].strip()}" for name in names), "",
                             ";".join(names), payload])
        text = "\n".join(["AWS4-HMAC-SHA256", f"{when:%Y%m%dT%H%M%SZ}", self._scope(when), hashlib.sha256(request.encode()).hexdigest()])
        signing = ("AWS4" + self.secret).encode()
        for part in self._scope(when).split("/"):
            signing = _hmac(signing, part)
        return _hmac(signing, text).hex()

    def _scope(self, when: dt.datetime) -> str:
        return f"{when:%Y%m%d}/{self.region}/s3/aws4_request"

    @staticmethod
    def _query(query: dict[str, str]) -> str:
        return "&".join(sorted(f"{_quoted(name)}={_quoted(value)}" for name, value in query.items()))

    @property
    def host(self) -> str:
        return urlsplit(self.endpoint).netloc

    def link(self, method: str, key: str, seconds: int, *, headers: dict[str, str] | None = None, query: dict[str, str] | None = None,
             when: dt.datetime | None = None) -> Link:
        """One request to one object, for whoever holds the link, until the seconds are over."""
        when, headers = when or dt.datetime.now(dt.timezone.utc), headers or {}
        signed = {"host": self.host, **{name.lower(): value for name, value in headers.items()}}
        asked = {**(query or {}), "X-Amz-Algorithm": "AWS4-HMAC-SHA256", "X-Amz-Credential": f"{self.key_id}/{self._scope(when)}",
                 "X-Amz-Date": f"{when:%Y%m%dT%H%M%SZ}", "X-Amz-Expires": str(seconds), "X-Amz-SignedHeaders": ";".join(sorted(signed))}
        signature = self._sign(when, method, key, asked, signed, "UNSIGNED-PAYLOAD")
        return Link(method, f"{self.endpoint}{self._path(key)}?{self._query(asked)}&X-Amz-Signature={signature}", seconds, headers)

    def _ask(self, method: str, key: str = "", query: dict[str, str] | None = None, body: bytes = b"", when: dt.datetime | None = None,
             **headers: str) -> Reply:
        """A request of the portal's own."""
        when, query, payload = when or dt.datetime.now(dt.timezone.utc), query or {}, hashlib.sha256(body).hexdigest()
        signed = {"host": self.host, "x-amz-content-sha256": payload, "x-amz-date": f"{when:%Y%m%dT%H%M%SZ}",
                  **{name.replace("_", "-"): value for name, value in headers.items()}}
        signature = self._sign(when, method, key, query, signed, payload)
        sent = {name: value for name, value in signed.items() if name != "host"}
        sent["Authorization"] = (f"AWS4-HMAC-SHA256 Credential={self.key_id}/{self._scope(when)}, "
                                 f"SignedHeaders={';'.join(sorted(signed))}, Signature={signature}")
        return call(method, self.endpoint + self._path(key) + ("?" + self._query(query) if query else ""), sent, body or None)

    # -------------------------------------------------- what it is used for

    def put_link(self, key: str, size: int, seconds: int) -> Link:
        return self.link("PUT", key, seconds, headers={"Content-Length": str(size), "If-None-Match": "*"})

    def get_link(self, key: str, seconds: int, filename: str) -> Link:
        """The file under its own name, and as nothing a browser would open by itself."""
        return self.link("GET", key, seconds, query={"response-content-disposition": "attachment; filename*=UTF-8''" + _quoted(filename),
                                                     "response-content-type": "application/octet-stream"})

    def size_of(self, key: str) -> int | None:
        """How large the object is; None when there is none."""
        reply = self._ask("HEAD", key)
        if reply.status == 404:
            return None
        if reply.status != 200:
            raise _refusal(reply, "look at an object")
        return int(reply.headers.get("content-length", "-1"))

    def delete(self, keys: list[str]) -> set[str]:
        """These objects, gone. The keys the storage did not delete; one that is not there is deleted."""
        kept: set[str] = set()
        for start in range(0, len(keys), DELETE_AT_ONCE):
            batch = keys[start:start + DELETE_AT_ONCE]
            body = ("<Delete>" + "".join(f"<Object><Key>{key}</Key></Object>" for key in batch) + "<Quiet>true</Quiet></Delete>").encode()
            reply = self._ask("POST", "", {"delete": ""}, body, content_md5=base64.b64encode(hashlib.md5(body).digest()).decode())   # noqa: S324 - what the API asks for
            if reply.status != 200:
                raise _refusal(reply, "delete objects")
            kept.update(_text(error, "Key") for error in _elements(reply.body, "Error"))
        return kept

    def objects(self, prefix: str = PREFIX) -> Iterator[Stored]:
        """Every object under the prefix, asked for a thousand at a time."""
        token = ""
        while True:
            reply = self._ask("GET", "", {"list-type": "2", "prefix": prefix, **({"continuation-token": token} if token else {})})
            if reply.status != 200:
                raise _refusal(reply, "list the bucket")
            for row in _elements(reply.body, "Contents"):
                yield Stored(_text(row, "Key"), int(_text(row, "Size")), dt.datetime.fromisoformat(_text(row, "LastModified").replace("Z", "+00:00")))
            token = next((element.text or "" for element in _elements(reply.body, "NextContinuationToken")), "")
            if not token:
                return

    def problems(self) -> list[str]:
        """What is wrong with the bucket and its key, found by using them:
        one small object is stored, fetched and deleted. Empty when it does
        everything the portal rests on."""
        found, key = [], f"{PREFIX}check-{secrets.token_hex(8)}"
        try:
            link = self.put_link(key, 4, 60)
            if (reply := self._follow(link, b"test")).status not in (200, 201):
                return [f"a file could not be stored: {_refusal(reply, 'store a file')}"]
            if self._follow(link, b"else").status < 400:
                found.append("a link to store a file works twice: the storage does not hold it to `if-none-match`")
            if self.size_of(key) != 4:
                found.append("the size it says a file has is not the one that was stored")
            other = key + "-size"
            if self._follow(self.put_link(other, 4, 60), b"longer than agreed").status < 400:
                found.append("a file may be larger than agreed: the storage does not hold a link to its signed `content-length`")
            if (reply := self._follow(self.get_link(key, 60, "test.txt"))).status != 200 or reply.body != b"test":
                found.append("the file that comes back is not the one that was stored")
            if call("GET", self.endpoint + self._path(key), {}, None).status < 400:
                found.append("THE BUCKET IS OPEN: its files can be fetched without a link. Take its public access away at the storage")
            if kept := self.delete([key, other]):
                found.append(f"it did not delete {len(kept)} file(s): the key may not delete")
            elif self.size_of(key) is not None:
                found.append("a deleted file is still there")
        except ObjectsError as failed:
            found.append(str(failed))
        return found

    @staticmethod
    def _follow(link: Link, body: bytes | None = None) -> Reply:
        # The body's own length goes out, which is the point of the test above.
        return call(link.method, link.url, {name: value for name, value in link.headers.items() if name != "Content-Length"}, body)


def _elements(body: bytes, name: str) -> list[ElementTree.Element]:
    """The elements of this name in an answer, whichever namespace it uses."""
    try:
        return [element for element in ElementTree.fromstring(body).iter() if element.tag.rpartition("}")[2] == name]
    except ElementTree.ParseError as unread:
        raise ObjectsError("The storage's answer is not XML") from unread


def _text(element: ElementTree.Element, name: str) -> str:
    return next((child.text or "" for child in element if child.tag.rpartition("}")[2] == name), "")


def _refusal(reply: Reply, wanted: str) -> ObjectsError:
    """Its refusal in a line: the status and the API's own code ("AccessDenied", "SignatureDoesNotMatch", ...)."""
    code = ""
    if reply.body:
        try:
            code = next((element.text or "" for element in _elements(reply.body, "Code")), "")
        except ObjectsError:
            pass
    return ObjectsError(f"The storage did not {wanted}: HTTP {reply.status}{' ' + code if code else ''}")


# ----------------------------------------------------------------- the set-up

REQUIRED = ("STORAGE_ENDPOINT", "STORAGE_BUCKET", "STORAGE_ACCESS_KEY_ID", "STORAGE_SECRET_ACCESS_KEY")


def missing_settings() -> list[str]:
    return ["ULTRASTORE_PORTAL_" + name for name in REQUIRED if not getattr(settings, name)]


def connected() -> bool:
    """Whether there is a storage behind the amounts: until then nothing is stored and nothing is sold."""
    return not missing_settings()


def bucket() -> Bucket:
    return Bucket(settings.STORAGE_ENDPOINT, settings.STORAGE_BUCKET, settings.STORAGE_ACCESS_KEY_ID, settings.STORAGE_SECRET_ACCESS_KEY,
                  settings.STORAGE_REGION)


def new_key() -> str:
    """The name of a new object: by chance, so that it says nothing about whose it is or what is in it."""
    return secrets.token_hex(20)
