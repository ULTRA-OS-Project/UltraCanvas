"""UltraAI's own worker (UltraAI/pool) against this server: what a donor's
computer really runs. The program is built with UltraAI's tests; without it
these tests are skipped.

    ULTRAAI_POOL_SHARE=../../build/ultraai_pool_share python -m pytest tests/test_share.py
"""

from __future__ import annotations

import os
import subprocess
from pathlib import Path

import pytest
from test_pool import ADMIN, Pool, auth, ready

BUILT = Path(__file__).resolve().parents[3] / "build" / "ultraai_pool_share"
PROGRAM = Path(os.environ.get("ULTRAAI_POOL_SHARE") or BUILT).resolve()
pytestmark = pytest.mark.skipif(not PROGRAM.is_file(), reason=f"{PROGRAM} is not built")


@pytest.fixture
def pool(tmp_path):
    p = Pool(tmp_path, poll_seconds=1.0, session_timeout=5.0, job_silence=3.0)
    p.programs = []
    yield p
    for program in p.programs:
        program.kill()
        program.wait()
    p.close()


def share(pool: Pool, *args: str) -> subprocess.Popen:
    program = subprocess.Popen([str(PROGRAM), "--address", str(pool.http.base_url), "--provider", "sums", "--model", "adder",
                                "--context", "8192", *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    pool.programs.append(program)
    return program


def test_joining_sharing_and_leaving(pool):
    code = pool.http.post("/v1/manage/invites", headers=ADMIN, json={}).json()["code"]
    program = share(pool, "--name", "Lab", "--invite", code)
    status = ready(pool)
    assert status["capacity"]["models"][0]["model"] == "adder"
    key = pool.key()
    answers = [pool.ask(key, f"Question {n}: what is it?") for n in range(3)]
    assert [a.status_code for a in answers] == [200] * 3
    assert answers[0].json()["choices"][0]["message"]["content"] == "Light is scattered by the air."
    with pool.http.stream("POST", "/v1/chat/completions", headers=auth(key), json={
            "stream": True, "messages": [{"role": "user", "content": "And streamed?"}]}) as r:
        chunks = [line for line in r.iter_lines() if '"content": "' in line]
    assert len(chunks) > 2                           # it came in parts
    donor = pool.http.get("/v1/manage/donors", headers=ADMIN).json()["donors"][0]
    assert donor["status"] == "approved" and donor["given"]["answers"] == 4
    said, _ = program.communicate(input="", timeout=10)      # the end of its input: it leaves
    assert program.returncode == 0 and "answering" in said and said.rstrip().endswith("stopped")
    assert pool.status()["capacity"]["computers"] == 0


def test_waiting_for_approval(pool):
    program = share(pool, "--name", "Unknown")
    first = program.stdout.readline().split()
    assert first[0] == "joined" and first[2] == "pending"
    pool.wait(lambda: pool.app.state.broker.sessions)
    assert pool.status()["capacity"]["computers"] == 0
    pool.http.post(f"/v1/manage/donors/{first[1]}/approve", headers=ADMIN)
    ready(pool)


def test_the_pool_starts_again(pool):
    _, token = pool.donor()
    share(pool, "--token", token)
    ready(pool)
    pool.app.state.broker.sessions.clear()           # what a new process knows of it
    ready(pool)
    assert pool.ask(pool.key()).status_code == 200


def test_a_donated_api(pool):
    _, token = pool.donor()
    share(pool, "--token", token, "--api", "--as", "llama-3.3-70b", "--daily", "60")
    pool.wait(lambda: pool.status()["capacity"]["apis"] == 1)
    key = pool.key()
    statuses = []
    for n in range(8):                               # until its 60 tokens a day are given
        statuses.append(pool.ask(key, model="llama-3.3-70b").status_code)
        if statuses[-1] != 200:
            break
    assert statuses[0] == 200 and statuses[-1] == 503
    pool.wait(lambda: pool.status()["capacity"]["apis"] == 0)


def test_a_wrong_token(pool):
    program = share(pool, "--token", "uapd_wrong")
    assert any("trouble" in line for line in program.stdout)     # to the end: it gives up by itself
    assert program.wait(timeout=10) == 1
