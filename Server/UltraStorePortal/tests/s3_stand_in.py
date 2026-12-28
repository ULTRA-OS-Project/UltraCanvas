"""A storage with the S3 API on this machine, in memory, for the tests and
for trying an application against a portal without an account anywhere:

    python tests/s3_stand_in.py 9000
    ULTRASTORE_PORTAL_STORAGE_ENDPOINT=http://127.0.0.1:9000 _BUCKET=files _ACCESS_KEY_ID=stand-in _SECRET_ACCESS_KEY=stand-in-secret

It reckons every signature itself, from the request as it arrived, and does
what the portal rests on: a link is good for its one object, its method and
its time, for a body of the signed length, and - with `if-none-match: *` -
once. It shares no code with ultrastore_portal/storage/objects.py, so that a
mistake there is not made twice.
"""

from __future__ import annotations

import base64
import datetime as dt
import hashlib
import hmac
import re
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qsl, quote, unquote, urlsplit

BUCKET, KEY_ID, SECRET, REGION = "files", "stand-in", "stand-in-secret", "auto"


class Storage(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, port: int = 0) -> None:
        super().__init__(("127.0.0.1", port), _Request)
        self.kept: dict[str, bytes] = {}
        self.dates: dict[str, dt.datetime] = {}
        self.seen: list[tuple[str, str, int]] = []   # method, key, status
        self.guard = threading.Lock()
        self.page = 1000        # of a listing
        self.fails = False      # every request answered with 500
        self.keeps: set[str] = set()   # objects it refuses to delete
        self.lax = False        # an S3 that ignores the signed length and if-none-match
        self.open_to_all = False

    @property
    def endpoint(self) -> str:
        return f"http://127.0.0.1:{self.server_port}"

    def begin(self) -> "Storage":
        threading.Thread(target=self.serve_forever, kwargs={"poll_interval": 0.02}, daemon=True).start()
        return self

    def end(self) -> None:
        self.shutdown()
        self.server_close()


class _Request(BaseHTTPRequestHandler):
    server: Storage
    protocol_version = "HTTP/1.1"

    def log_message(self, *args) -> None:
        pass

    def _say(self, status: int, body: bytes = b"", **headers: str) -> None:
        self.server.seen.append((self.command, self.key, status))
        self.send_response(status)
        size = headers.pop("size", str(len(body)))
        for name, value in headers.items():
            self.send_header(name.replace("_", "-"), value)
        self.send_header("Content-Length", size)
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def _no(self, status: int, code: str) -> None:
        self._say(status, f"<Error><Code>{code}</Code><Message>no</Message></Error>".encode(), Content_Type="application/xml")

    # ------------------------------------------------------------ signatures

    def _signature(self, scope: str, stamp: str, names: str, payload: str, query: list[tuple[str, str]]) -> str:
        head = ""
        for name in names.split(";"):
            head += name + ":" + " ".join((self.headers.get(name) or "").split()) + "\n"
        pairs = sorted((quote(k, safe="-_.~"), quote(v, safe="-_.~")) for k, v in query)
        canonical = f"{self.command}\n{urlsplit(self.path).path}\n" + "&".join(f"{k}={v}" for k, v in pairs) + f"\n{head}\n{names}\n{payload}"
        key = b"AWS4" + SECRET.encode()
        for part in scope.split("/"):
            key = hmac.digest(key, part.encode(), "sha256")
        digest = hashlib.sha256(canonical.encode()).hexdigest()
        return hmac.digest(key, f"AWS4-HMAC-SHA256\n{stamp}\n{scope}\n{digest}".encode(), "sha256").hex()

    def _refused(self, body: bytes) -> tuple[int, str] | None:
        """Why this request is not allowed, as status and code; None when it is."""
        query = parse_qsl(urlsplit(self.path).query, keep_blank_values=True)
        asked = dict(query)
        now = dt.datetime.now(dt.timezone.utc)
        if "X-Amz-Signature" in asked:
            credential, stamp, names = asked["X-Amz-Credential"], asked["X-Amz-Date"], asked["X-Amz-SignedHeaders"]
            payload, given = "UNSIGNED-PAYLOAD", asked["X-Amz-Signature"]
            query = [(k, v) for k, v in query if k != "X-Amz-Signature"]
            until = _time(stamp) + dt.timedelta(seconds=int(asked["X-Amz-Expires"]))
        elif found := re.fullmatch(r"AWS4-HMAC-SHA256 Credential=(\S+), SignedHeaders=(\S+), Signature=(\w+)", self.headers.get("Authorization", "")):
            credential, names, given = found.groups()
            stamp, payload = self.headers["x-amz-date"], self.headers["x-amz-content-sha256"]
            if payload not in ("UNSIGNED-PAYLOAD", hashlib.sha256(body).hexdigest()):
                return 400, "XAmzContentSHA256Mismatch"
            until = _time(stamp) + dt.timedelta(minutes=15)
        else:
            return None if self.server.open_to_all and self.command == "GET" else (403, "AccessDenied")
        key_id, _, scope = credential.partition("/")
        if key_id != KEY_ID or scope != f"{stamp[:8]}/{REGION}/s3/aws4_request" or "host" not in names.split(";"):
            return 403, "InvalidAccessKeyId"
        if now > until or _time(stamp) > now + dt.timedelta(minutes=15):
            return 403, "AccessDenied"
        if self.server.lax and "content-length" in names:
            return None
        return None if hmac.compare_digest(given, self._signature(scope, stamp, names, payload, query)) else (403, "SignatureDoesNotMatch")

    # -------------------------------------------------------------- requests

    def _handle(self) -> None:
        parts = urlsplit(self.path)
        bucket, _, key = unquote(parts.path).lstrip("/").partition("/")
        self.key = key
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if self.server.fails:
            return self._no(500, "InternalError")
        if refused := self._refused(body):
            return self._no(*refused)
        if bucket != BUCKET:
            return self._no(404, "NoSuchBucket")
        query = dict(parse_qsl(parts.query, keep_blank_values=True))
        with self.server.guard:
            getattr(self, "_" + self.command.lower())(key, query, body)

    do_GET = do_HEAD = do_PUT = do_POST = do_DELETE = _handle

    def _put(self, key, query, body):
        if self.headers.get("If-None-Match") == "*" and key in self.server.kept and not self.server.lax:
            return self._no(412, "PreconditionFailed")
        self.server.kept[key], self.server.dates[key] = body, dt.datetime.now(dt.timezone.utc)
        self._say(200, ETag=f'"{hashlib.md5(body).hexdigest()}"')

    def _head(self, key, query, body):
        if key not in self.server.kept:
            return self._say(404)
        self._say(200, size=str(len(self.server.kept[key])))

    def _get(self, key, query, body):
        if key:
            if key not in self.server.kept:
                return self._no(404, "NoSuchKey")
            whole = self.server.kept[key]
            headers = {"Content_Type": query.get("response-content-type", "binary/octet-stream"), "ETag": f'"{hashlib.md5(whole).hexdigest()}"'}
            if "response-content-disposition" in query:
                headers["Content_Disposition"] = query["response-content-disposition"]
            if part := re.fullmatch(r"bytes=(\d+)-", self.headers.get("Range", "")):   # a download that goes on after a break
                start = int(part[1])
                if start >= len(whole):
                    return self._say(416, Content_Range=f"bytes */{len(whole)}")
                return self._say(206, whole[start:], Content_Range=f"bytes {start}-{len(whole) - 1}/{len(whole)}", **headers)
            return self._say(200, whole, **headers)
        keys = sorted(name for name in self.server.kept if name.startswith(query.get("prefix", "")) and name > query.get("continuation-token", ""))
        page = keys[:self.server.page]
        rows = "".join(f"<Contents><Key>{name}</Key><LastModified>{self.server.dates[name]:%Y-%m-%dT%H:%M:%S.000Z}</LastModified>"
                       f"<Size>{len(self.server.kept[name])}</Size></Contents>" for name in page)
        more = f"<NextContinuationToken>{page[-1]}</NextContinuationToken>" if len(keys) > len(page) else ""
        self._say(200, f'<?xml version="1.0"?><ListBucketResult xmlns="http://s3.amazonaws.com/doc/2006-03-01/">{rows}{more}</ListBucketResult>'.encode())

    def _post(self, key, query, body):
        if "delete" not in query or self.headers.get("Content-MD5") != base64.b64encode(hashlib.md5(body).digest()).decode():
            return self._no(400, "InvalidDigest")
        failed = ""
        for name in re.findall("<Key>([^<]*)</Key>", body.decode()):
            if name in self.server.keeps:
                failed += f"<Error><Key>{name}</Key><Code>AccessDenied</Code></Error>"
            else:
                self.server.kept.pop(name, None)
        self._say(200, f'<DeleteResult xmlns="http://s3.amazonaws.com/doc/2006-03-01/">{failed}</DeleteResult>'.encode())


def _time(stamp: str) -> dt.datetime:
    return dt.datetime.strptime(stamp, "%Y%m%dT%H%M%SZ").replace(tzinfo=dt.timezone.utc)


if __name__ == "__main__":
    storage = Storage(int(sys.argv[1]) if len(sys.argv) > 1 else 9000)
    print(f"{storage.endpoint}, bucket {BUCKET}, key {KEY_ID} / {SECRET}", flush=True)
    storage.serve_forever()
