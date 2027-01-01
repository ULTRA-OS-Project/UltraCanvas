"""What the service and the nginx in front of it write down.

UltraMail's privacy declaration (Docs/Legal/Privacy/UltraMail.md, section 5.2)
promises that the connection log is deleted after 14 days and that the
authorization code stays out of it. The tests run the real thing - the
process systemd starts, nginx with deploy/nginx.conf, logrotate with
deploy/logrotate - and read what it wrote, and what is left of it.
"""

from __future__ import annotations

import datetime
import gzip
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
    """deploy/nginx.conf as it is - a server whose certificate is there takes
    it unchanged - but on a free port, and with its files and a certificate of
    its own in `directory`, so it runs without root."""
    subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
                    "-nodes", "-days", "1", "-subj", "/CN=oauth-callback.ultraos.eu",
                    "-keyout", str(directory / "privkey.pem"), "-out", str(directory / "fullchain.pem")],
                   check=True, capture_output=True)
    (directory / "options-ssl-nginx.conf").write_text("")   # certbot's
    (directory / "oauth-callback").mkdir()
    site = (SERVICE / "deploy" / "nginx.conf").read_text()
    site = site.replace("/etc/letsencrypt/live/oauth-callback.ultraos.eu/", f"{directory}/")
    site = site.replace("/etc/letsencrypt/", f"{directory}/")
    site = re.sub(r"^\s*listen \[::\].*\n", "", site, flags=re.M)
    site = site.replace("listen 80;", f"listen 127.0.0.1:{free_port()};")
    site = site.replace("listen 443 ssl http2;", f"listen 127.0.0.1:{port} ssl http2;")
    site = site.replace("/var/log/", f"{directory}/")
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
    checked = subprocess.run(["nginx", "-t", "-p", str(tmp_path), "-c", str(conf)], capture_output=True, text=True)
    assert checked.returncode == 0, checked.stderr
    process = subprocess.Popen(["nginx", "-p", str(tmp_path), "-c", str(conf)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        wait_for(port, process)
        with httpx.Client(base_url=f"https://127.0.0.1:{port}", trust_env=False, verify=False) as visitor:
            assert visitor.get("/healthz").status_code == 502
            # Past the burst of 20 as well: a refused request is an error too.
            answers = {visitor.get("/callback/yahoo", params={"state": "STATE-1", "code": CODE}).status_code
                       for _ in range(30)}
            assert answers == {502, 503}
    finally:
        process.terminate()
        process.wait(timeout=20)
    logs = {str(p.relative_to(tmp_path)): p.read_text() for p in tmp_path.rglob("*.log")}
    assert "/healthz" in logs["oauth-callback/access.log"]   # the logs are on
    assert "/healthz" in logs["oauth-callback/error.log"]
    for name, written in logs.items():
        for secret in (CODE, "STATE-1"):
            assert secret not in written, f"{secret} is in {name}:\n{written[:600]}"


@pytest.mark.skipif(shutil.which("logrotate") is None, reason="logrotate is not installed")
def test_the_logs_are_gone_after_14_days(tmp_path):
    """Every log deploy/nginx.conf writes, beside the rule Debian's nginx
    package brings - also when nothing more is written."""
    site = (SERVICE / "deploy" / "nginx.conf").read_text()
    logs = [Path(str(tmp_path) + name) for name in re.findall(r"^\s*(?:access|error)_log\s+(/var/log/[^\s;]+)", site, re.M)]
    assert len(logs) == 2
    for log in logs:
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_text(f"{VISITOR} was here\n")
    (tmp_path / "var/log/nginx").mkdir(exist_ok=True)

    rule = (SERVICE / "deploy" / "logrotate").read_text()
    rule = rule.replace("/var/", f"{tmp_path}/var/").replace("create 0640 www-data adm", "create")   # not root here
    conf = tmp_path / "logrotate.conf"
    conf.write_text(f"{tmp_path}/var/log/nginx/*.log {{\n    daily\n    rotate 14\n    missingok\n}}\n{rule}")
    state = tmp_path / "state"
    yesterday = datetime.date.today() - datetime.timedelta(days=1)

    def holding() -> list[str]:
        return [p.name for log in logs for p in log.parent.iterdir()
                if VISITOR.encode() in (gzip.open(p).read() if p.suffix == ".gz" else p.read_bytes())]

    for day in range(1, 15):
        assert holding(), f"gone before day {day}"   # it is kept that long, for finding faults
        state.write_text("logrotate state -- version 2\n" + "".join(
            f'"{log}" {yesterday.year}-{yesterday.month}-{yesterday.day}-0:0:0\n' for log in logs))
        run = subprocess.run(["logrotate", "-s", str(state), str(conf)], capture_output=True, text=True)
        assert run.returncode == 0, run.stderr
    assert not holding()
