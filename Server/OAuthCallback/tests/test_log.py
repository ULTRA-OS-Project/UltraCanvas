"""What the service and the nginx in front of it write down.

UltraMail's privacy declaration (Docs/Legal/Privacy/UltraMail.md, section 5.2)
promises that the connection log is deleted after 14 days and that the
authorization code stays out of it. Both tests run the real thing - the
process systemd starts, and nginx with deploy/nginx.conf - and read what it
wrote.
"""

from __future__ import annotations

import os
import re
import shutil
import socket
import subprocess
import sys
import time
from pathlib import Path

import httpx
import pytest

from test_app import pkce

SERVICE = Path(__file__).resolve().parent.parent
VISITOR = "203.0.113.77"
CODE = "SECRET-CODE-4711"
ADDRESS = "erika@example.com"


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def wait_for(port: int, process: subprocess.Popen) -> None:
    for _ in range(300):
        if process.poll() is not None:
            break
        try:
            socket.create_connection(("127.0.0.1", port), timeout=1).close()
            return
        except OSError:
            time.sleep(0.05)
    pytest.fail(f"nothing answers on port {port}")


def test_the_process_logs_no_visitor_and_no_code(tmp_path):
    port = free_port()
    log = tmp_path / "journal"
    env = {**os.environ,
           "OAUTH_CALLBACK_ENV_FILE": str(tmp_path / "none"),
           "OAUTH_CALLBACK_PUBLIC_URL": "https://oauth-callback.example",
           "OAUTH_CALLBACK_YAHOO_CLIENT_ID": "y-id",
           "OAUTH_CALLBACK_YAHOO_CLIENT_SECRET": "y-secret"}
    with log.open("wb") as out:
        process = subprocess.Popen([sys.executable, "-m", "oauth_callback", "--port", str(port)],
                                   cwd=SERVICE, env=env, stdout=out, stderr=subprocess.STDOUT)
        try:
            wait_for(port, process)
            with httpx.Client(base_url=f"http://127.0.0.1:{port}", trust_env=False,
                              headers={"X-Forwarded-For": VISITOR}) as visitor:
                _, challenge = pkce()
                started = visitor.post("/v1/sessions", data={
                    "provider": "yahoo", "code_challenge": challenge, "login_hint": ADDRESS,
                    "client": "UltraMail"})
                assert started.status_code == 200, started.text
                session = started.json()
                state = httpx.URL(session["authorization_url"]).params["state"]
                answer = {"state": state, "code": CODE}
                assert "Signed in" in visitor.get("/callback/yahoo", params=answer).text
                # Opened again, and one nobody asked for.
                visitor.get("/callback/yahoo", params=answer)
                visitor.get("/callback/yahoo", params={"state": "unknown", "code": CODE})
                collected = visitor.get(f"/v1/sessions/{session['session_id']}")
                assert collected.json()["code"] == CODE
                assert visitor.get("/nowhere").status_code == 404
        finally:
            process.terminate()
            process.wait(timeout=20)
    written = log.read_text()
    assert "sign-in answered: provider=yahoo" in written   # it does keep a log
    for secret in (VISITOR, CODE, state, session["session_id"], ADDRESS, "/callback/"):
        assert secret not in written, f"{secret} is in the log:\n{written}"


def nginx_conf(directory: Path, port: int, service_port: int) -> Path:
    """deploy/nginx.conf as it is, but on a free port, without TLS, and with
    its files in `directory` - so it runs without root and certificates."""
    site = (SERVICE / "deploy" / "nginx.conf").read_text()
    site = re.sub(r"^\s*listen \[::\].*\n", "", site, flags=re.M)
    site = site.replace("listen 80;", f"listen 127.0.0.1:{free_port()};")
    site = site.replace("listen 443 ssl http2;", f"listen 127.0.0.1:{port};")
    site = site.replace("/var/log/nginx/", f"{directory}/")
    site = site.replace("http://127.0.0.1:8787", f"http://127.0.0.1:{service_port}")
    temp = "".join(f"{kind}_temp_path {directory}/{kind};\n"
                   for kind in ("client_body", "proxy", "fastcgi", "uwsgi", "scgi"))
    conf = directory / "nginx.conf"
    conf.write_text(f"daemon off;\nmaster_process off;\npid {directory}/nginx.pid;\n"
                    f"error_log {directory}/main.error.log;\n"
                    f"events {{}}\nhttp {{\naccess_log {directory}/main.access.log;\n{temp}{site}}}\n")
    return conf


@pytest.mark.skipif(shutil.which("nginx") is None, reason="nginx is not installed")
def test_nginx_logs_no_code(tmp_path):
    port = free_port()
    # Nothing listens where the service should: nginx writes its error log.
    conf = nginx_conf(tmp_path, port, service_port=free_port())
    process = subprocess.Popen(["nginx", "-p", str(tmp_path), "-c", str(conf)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        wait_for(port, process)
        with httpx.Client(base_url=f"http://127.0.0.1:{port}", trust_env=False) as visitor:
            assert visitor.get("/healthz").status_code == 502
            # Past the burst of 20 as well: a refused request is an error too.
            answers = {visitor.get("/callback/yahoo", params={"state": "STATE-1", "code": CODE}).status_code
                       for _ in range(30)}
            assert answers == {502, 503}
    finally:
        process.terminate()
        process.wait(timeout=20)
    logs = {p.name: p.read_text() for p in tmp_path.glob("*.log")}
    assert "/healthz" in logs["oauth-callback.access.log"]   # the logs are on
    assert "/healthz" in logs["oauth-callback.error.log"]
    for name, written in logs.items():
        for secret in (CODE, "STATE-1"):
            assert secret not in written, f"{secret} is in {name}:\n{written[:600]}"
