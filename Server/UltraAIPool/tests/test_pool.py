"""The pool over HTTP, with computers played by threads: a real server on a
loopback port, because a computer's request for work and a student's
question wait for each other."""

from __future__ import annotations

import json
import re
import socket
import threading
import time

import httpx
import pytest
import uvicorn

from ultraai_pool.app import create_app
from ultraai_pool.broker import redacted
from ultraai_pool.config import Settings
from ultraai_pool.store import normal_key

ADMIN = {"Authorization": "Bearer admin-secret"}


def auth(token: str) -> dict:
    return {"Authorization": f"Bearer {token}"}


class Pool:
    def __init__(self, tmp_path, **changes) -> None:
        fast = dict(poll_seconds=0.6, session_timeout=3.0, job_silence=1.2, wait_seconds=4.0, sweep_seconds=0.1,
                    sample_seconds=0.5, joins_per_hour=1000)
        self.settings = Settings(database=str(tmp_path / "pool.sqlite3"), admin_token="admin-secret", **{**fast, **changes})
        self.app = create_app(self.settings)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        self.server = uvicorn.Server(uvicorn.Config(self.app, host="127.0.0.1", port=self.port, log_level="warning"))
        self.thread = threading.Thread(target=self.server.run, daemon=True)
        self.thread.start()
        self.http = httpx.Client(base_url=f"http://127.0.0.1:{self.port}", timeout=20)
        for _ in range(200):
            if self.server.started:
                break
            time.sleep(0.02)
        self.computers: list[Computer] = []

    def close(self) -> None:
        for c in self.computers:
            c.stop()
        self.server.should_exit = True
        self.thread.join(5)
        self.http.close()

    def donor(self, invited: bool = True, **body) -> tuple[str, str]:
        if invited:
            body["invite"] = self.http.post("/v1/manage/invites", headers=ADMIN, json={"note": "test"}).json()["code"]
        r = self.http.post("/v1/pool/donors", json={"name": "Ada", "country": "Germany", "latitude": 52.52, "longitude": 13.41, **body})
        assert r.status_code == 201, r.text
        return r.json()["donor"]["id"], r.json()["token"]

    def institution(self, **body) -> dict:
        r = self.http.post("/v1/manage/institutions", headers=ADMIN, json={
            "name": "University of Test", "country": "Ghana", "latitude": 5.6512, "longitude": -0.187, **body})
        assert r.status_code == 201, r.text
        return r.json()

    def key(self, institution: dict | None = None, **body) -> str:
        institution = institution or self.institution()
        r = self.http.post(f"/v1/manage/institutions/{institution['institution']['id']}/keys",
                           headers=auth(institution["manager_token"]), json={"label": "Physics", **body})
        assert r.status_code == 201, r.text
        return r.json()["keys"][0]["key"]

    def computer(self, token: str, **kw) -> "Computer":
        c = Computer(self, token, **kw)
        self.computers.append(c)
        return c

    def status(self) -> dict:
        r = self.http.get("/v1/pool/status")
        assert r.status_code == 200, r.text
        return r.json()

    def wait(self, what, seconds: float = 5.0):
        end = time.time() + seconds
        while time.time() < end:
            got = what()
            if got:
                return got
            time.sleep(0.03)
        raise AssertionError("waited in vain")

    def ask(self, key: str, question: str = "Why is the sky blue?", **body) -> httpx.Response:
        return self.http.post("/v1/chat/completions", headers=auth(key),
                              json={"messages": [{"role": "user", "content": question}], **body})


class Computer:
    """A donor's program: answers known sums right and everything else with `say`."""

    def __init__(self, pool: Pool, token: str, say=("Rayleigh ", "scattering."), offers=None, right=True,
                 silent=False, slots=1, delay=0.0, error=None, computer="") -> None:
        self.pool, self.token, self.say, self.right = pool, token, say, right
        self.silent, self.delay, self.error = silent, delay, error
        self.seen: list[dict] = []
        self.stopped = threading.Event()
        self.told_to_stop = threading.Event()
        self.http = httpx.Client(base_url=pool.http.base_url, timeout=20, headers=auth(token))
        r = self.http.post("/v1/worker/connect", json={
            "offers": offers or [{"id": "m", "kind": "model", "model": "gemma-4-e4b-q4", "runs_on": "gpu", "context": 8192}],
            "slots": slots, "computer": computer,
            "hardware": {"platform": "win-x64", "memory_bytes": 32 << 30, "gpu": "Intel(R) Arc(TM) Graphics", "npu": "Intel(R) AI Boost"}})
        assert r.status_code == 200, r.text
        self.session, self.status = r.json()["session"], r.json()["status"]
        self.threads = [threading.Thread(target=self.run, daemon=True) for _ in range(slots)]
        for t in self.threads:
            t.start()

    def tell(self, job: dict, **body) -> bool:
        r = self.http.post(f"/v1/worker/jobs/{job['id']}", json={"session": self.session, **body})
        return r.status_code == 200 and r.json()["go_on"]

    def run(self) -> None:
        while not self.stopped.is_set():
            try:
                r = self.http.post("/v1/worker/poll", json={"session": self.session})
            except httpx.HTTPError:
                return
            if r.status_code == 204:
                continue
            if r.status_code != 200:
                return
            job = r.json()["job"]
            self.seen.append(job)
            numbers = re.findall(r"\d+", job["messages"][-1]["content"])
            is_sum = len(job["messages"]) == 1 and len(numbers) == 2 and "number" in job["messages"][0]["content"]
            if is_sum:
                self.tell(job, part=0, text=str(sum(map(int, numbers))) if self.right else "I like turtles")
                self.tell(job, done={"output_tokens": 2, "input_tokens": 12})
                continue
            if self.silent:
                continue
            if self.error:
                self.tell(job, error=self.error)
                continue
            for part, words in enumerate(self.say):
                if self.delay:
                    time.sleep(self.delay)
                if not self.tell(job, part=part, text=words):
                    self.told_to_stop.set()
                    break
            else:
                self.tell(job, done={"output_tokens": 5, "input_tokens": 20, "finish_reason": "stop"})

    def stop(self) -> None:
        self.stopped.set()


@pytest.fixture
def pool(tmp_path):
    p = Pool(tmp_path)
    yield p
    p.close()


def ready(pool: Pool, computers: int = 1) -> dict:
    return pool.wait(lambda: (s := pool.status())["capacity"]["computers"] >= computers and s)


def test_a_question_is_answered_and_counted(pool):
    donor_id, token = pool.donor()
    c = pool.computer(token)
    ready(pool)
    university = pool.institution(system_prompt="Use SI units.")
    key = pool.key(university)
    r = pool.ask(key)
    assert r.status_code == 200, r.text
    body = r.json()
    assert body["choices"][0]["message"] == {"role": "assistant", "content": "Rayleigh scattering."}
    assert body["model"] == "gemma-4-e4b-q4" and body["usage"]["completion_tokens"] == 5
    # The computer learns the question, never who asks.
    job = c.seen[-1]
    assert set(job) == {"id", "offer", "model", "messages", "max_tokens", "temperature"}
    assert "University of Test" not in json.dumps(job) and "Physics" not in json.dumps(job)
    assert job["messages"][0]["role"] == "system" and "Use SI units." in job["messages"][0]["content"]
    mine = pool.http.get("/v1/pool/donor", headers=auth(token)).json()
    assert mine["given_today"] == {"answers": 1, "tokens": 5} and mine["id"] == donor_id
    k = pool.http.get("/v1/pool/key", headers=auth(key)).json()
    assert k["institution"] == "University of Test" and k["used_today"] == 25 and k["left_today"] is None
    assert k["models"] == ["gemma-4-e4b-q4"]
    assert pool.status()["given"]["today"] == {"answers": 1, "tokens": 5}


def test_what_was_asked_is_never_written_down(pool, tmp_path):
    _, token = pool.donor()
    pool.computer(token, say=("a very secret answer",))
    ready(pool)
    assert pool.ask(pool.key(), "a very secret question").status_code == 200
    pool.app.state.store._run("PRAGMA wal_checkpoint(TRUNCATE)")
    kept = b"".join(p.read_bytes() for p in tmp_path.iterdir())
    assert b"very secret" not in kept
    assert token.encode() not in kept


def test_streaming(pool):
    _, token = pool.donor()
    pool.computer(token)
    ready(pool)
    with pool.http.stream("POST", "/v1/chat/completions", headers=auth(pool.key()), json={
            "model": "auto", "stream": True, "stream_options": {"include_usage": True},
            "messages": [{"role": "user", "content": [{"type": "text", "text": "Hello"}]}]}) as r:
        assert r.status_code == 200 and r.headers["content-type"].startswith("text/event-stream")
        lines = [line for line in r.iter_lines() if line]
    data = [line[6:] for line in lines if line.startswith("data: ")]
    assert data[-1] == "[DONE]"
    chunks = [json.loads(d) for d in data[:-1]]
    assert "".join(c["choices"][0]["delta"].get("content", "") for c in chunks if c["choices"]) == "Rayleigh scattering."
    assert chunks[-1]["usage"]["completion_tokens"] == 5 and chunks[-2]["choices"][0]["finish_reason"] == "stop"
    assert ": started" in lines


def test_a_donor_without_an_invitation_waits_for_approval(pool):
    donor_id, token = pool.donor(invited=False)
    c = pool.computer(token)
    assert c.status == "pending"
    time.sleep(0.4)
    assert pool.status()["capacity"]["computers"] == 0 and not c.seen
    key = pool.key()
    r = pool.ask(key)
    assert r.status_code == 503 and r.json()["error"]["code"] == "busy"
    assert pool.http.post(f"/v1/manage/donors/{donor_id}/approve", headers=ADMIN).status_code == 200
    ready(pool)
    assert pool.ask(key).status_code == 200


def test_a_computer_that_answers_wrong_gets_no_questions_and_is_suspended(pool, monkeypatch):
    monkeypatch.setattr("ultraai_pool.broker.COOL_SECONDS", 0.05)
    donor_id, token = pool.donor()
    pool.computer(token, right=False)
    pool.wait(lambda: [d for d in pool.http.get("/v1/manage/donors", headers=ADMIN).json()["donors"]
                       if d["id"] == donor_id and d["status"] == "suspended"])
    assert pool.status()["capacity"]["computers"] == 0
    r = pool.http.post("/v1/worker/connect", headers=auth(token), json={"offers": [{"id": "m", "kind": "model", "model": "x"}]})
    assert r.status_code == 403 and r.json()["error"] == "suspended"


def test_a_silent_computer_loses_the_question_to_another(pool):
    _, one = pool.donor()
    pool.computer(one, silent=True)
    ready(pool)
    key = pool.key()
    result: list[httpx.Response] = []
    asking = threading.Thread(target=lambda: result.append(pool.ask(key)))
    asking.start()
    pool.wait(lambda: pool.status()["capacity"]["busy"] == 1)
    _, two = pool.donor()
    pool.computer(two)
    asking.join(10)
    assert result[0].status_code == 200 and result[0].json()["choices"][0]["message"]["content"] == "Rayleigh scattering."


def test_a_failing_computer_is_named_when_there_is_no_other(pool):
    _, token = pool.donor()
    pool.computer(token, error={"code": "engine", "message": "out of memory"})
    ready(pool)
    r = pool.ask(pool.key())
    assert r.status_code == 503 and "out of memory" in r.json()["error"]["message"]


def test_an_api_needs_its_terms_confirmed_and_an_institution_that_allows_it(pool):
    _, token = pool.donor()
    offer = {"id": "a", "kind": "api", "model": "llama-3.3-70b"}
    r = pool.http.post("/v1/worker/connect", headers=auth(token), json={"offers": [offer]})
    assert r.status_code == 400 and r.json()["error"] == "terms_not_confirmed"
    pool.computer(token, offers=[{**offer, "terms_confirmed": True}])
    s = pool.wait(lambda: (s := pool.status())["capacity"]["apis"] == 1 and s)
    assert s["capacity"]["computers"] == 0 and s["capacity"]["gpus"] == 0
    school = pool.key(pool.institution(name="School of Test", kind="school"))
    university = pool.key(pool.institution())
    assert pool.ask(school).status_code == 503
    assert pool.http.get("/v1/models", headers=auth(school)).json()["data"][1:] == []
    r = pool.ask(university, model="llama-3.3-70b")
    assert r.status_code == 200 and r.json()["model"] == "llama-3.3-70b"


def test_the_allowance_of_a_key_and_of_an_institution(pool):
    _, token = pool.donor()
    pool.computer(token)
    ready(pool)
    university = pool.institution(daily_tokens=30)
    small, other = pool.key(university, daily_tokens=20), pool.key(university)
    assert pool.ask(small).status_code == 200        # 25 tokens
    r = pool.ask(small)
    assert r.status_code == 429 and r.json()["error"]["code"] == "allowance_used"
    assert pool.http.get("/v1/pool/key", headers=auth(other)).json()["left_today"] == 5
    assert pool.ask(other).status_code == 200
    assert pool.ask(other).status_code == 429
    # A manager does not raise the institution's allowance, the administrator does.
    path = f"/v1/manage/institutions/{university['institution']['id']}"
    r = pool.http.patch(path, headers=auth(university["manager_token"]), json={"daily_tokens": 10 ** 9, "place": "Accra"})
    assert r.json()["daily_tokens"] == 30 and r.json()["place"] == "Accra"
    assert pool.http.patch(path, headers=ADMIN, json={"daily_tokens": 1000}).json()["daily_tokens"] == 1000
    assert pool.ask(other).status_code == 200


def test_an_asker_who_leaves_frees_the_computer(pool):
    _, token = pool.donor()
    c = pool.computer(token, say=("word ",) * 60, delay=0.05)
    ready(pool)
    with pool.http.stream("POST", "/v1/chat/completions", headers=auth(pool.key()), json={
            "stream": True, "messages": [{"role": "user", "content": "long"}]}) as r:
        for line in r.iter_lines():
            if "word" in line:
                break
    assert c.told_to_stop.wait(3)
    pool.wait(lambda: pool.status()["capacity"]["busy"] == 0)


def test_the_small_university_does_not_wait_for_the_large_one(pool):
    _, token = pool.donor()
    c = pool.computer(token, delay=0.15)
    ready(pool)
    large, small = pool.institution(name="Large"), pool.institution(name="Small")
    askers = [threading.Thread(target=pool.ask, args=(pool.key(large), f"large {n}")) for n in range(4)]
    for a in askers:
        a.start()
        time.sleep(0.05)
    last = threading.Thread(target=pool.ask, args=(pool.key(small), "small 0"))
    last.start()
    for a in askers + [last]:
        a.join(15)
    order = [j["messages"][-1]["content"] for j in c.seen if j["messages"][0]["role"] == "system"]
    assert sorted(order) == ["large 0", "large 1", "large 2", "large 3", "small 0"]
    assert order.index("small 0") < order.index("large 2"), order


def test_one_key_asks_two_questions_at_a_time(pool):
    _, token = pool.donor()
    pool.computer(token, delay=0.4)
    ready(pool)
    key = pool.key()
    askers = [threading.Thread(target=pool.ask, args=(key,)) for _ in range(2)]
    for a in askers:
        a.start()
    pool.wait(lambda: pool.status()["capacity"]["busy"] + pool.status()["capacity"]["waiting"] == 2)
    assert pool.ask(key).status_code == 429
    for a in askers:
        a.join(10)


def test_the_map_shows_towns_not_houses(pool):
    _, token = pool.donor(latitude=52.5219, longitude=13.4132, contact="ada@example.org")
    _, hidden = pool.donor(on_map=False)
    pool.computer(token)
    pool.computer(hidden)
    s = ready(pool, 2)
    assert s["offers"] == [{"latitude": 53.0, "longitude": 13.0, "country": "Germany", "computers": 1, "apis": 0,
                            "tokens_per_second": s["offers"][0]["tokens_per_second"]}]
    pool.institution(name="Shown")
    pool.institution(name="Hidden", on_map=False)
    s = pool.status()
    assert s["users"] == [{"name": "Shown", "kind": "university", "country": "Ghana", "latitude": 5.7, "longitude": -0.2, "active_today": False}]
    assert s["institutions"] == 2 and "Ada" not in json.dumps(s) and "example.org" not in json.dumps(s)
    c = s["capacity"]
    assert c["computers"] == 2 and c["npus"] == 2 and c["memory_bytes"] == 64 << 30 and c["tokens_per_second"] > 0
    pool.wait(lambda: pool.status()["last_day"])


def test_a_computer_that_comes_back_is_counted_once(pool):
    _, token = pool.donor()
    pool.computer(token, computer="abc")
    ready(pool)
    pool.computer(token, computer="abc")
    pool.wait(lambda: len(pool.app.state.broker.sessions) == 1)
    assert ready(pool)["capacity"]["computers"] == 1


def test_a_computer_back_from_a_rest_is_not_checked_again(pool):
    _, token = pool.donor()
    c = pool.computer(token, computer="abc")
    ready(pool)
    c.stop()
    c.http.post("/v1/worker/disconnect", json={"session": c.session})
    assert pool.status()["capacity"]["computers"] == 0
    back = pool.computer(token, computer="abc")
    assert pool.status()["capacity"]["computers"] == 1
    time.sleep(0.3)
    assert back.seen == []


def test_a_question_too_long_for_a_model_goes_to_one_that_takes_it(pool):
    _, token = pool.donor()
    small = pool.computer(token, offers=[{"id": "s", "kind": "model", "model": "small", "context": 2048}])
    large = pool.computer(token, offers=[{"id": "l", "kind": "model", "model": "large", "context": 32768}])
    ready(pool, 2)
    key = pool.key()
    assert pool.ask(key, "word " * 3000).json()["model"] == "large"
    assert pool.ask(key, "word " * 3000, model="small").status_code == 503
    assert pool.ask(key, model="small").status_code == 200
    assert len(small.seen) == 2 and len(large.seen) == 2


def test_a_computer_that_vanishes_is_forgotten(pool):
    _, token = pool.donor()
    c = pool.computer(token)
    ready(pool)
    c.stop()
    pool.wait(lambda: pool.status()["capacity"]["computers"] == 0, 8)


def test_who_may_manage_what(pool):
    first, second = pool.institution(), pool.institution(name="Other")
    path = f"/v1/manage/institutions/{second['institution']['id']}"
    mine = auth(first["manager_token"])
    assert pool.http.get(path, headers=mine).status_code == 403
    assert pool.http.post(path + "/keys", headers=mine, json={"label": "x"}).status_code == 403
    assert pool.http.get("/v1/manage/donors", headers=mine).status_code == 403
    assert pool.http.post(path + "/approve", headers=mine).status_code == 403
    assert pool.http.get("/v1/manage/whoami", headers=mine).json()["role"] == "manager"
    assert pool.http.get("/v1/manage/whoami", headers=auth("wrong")).status_code == 401
    assert pool.http.get("/v1/manage/whoami").status_code == 401
    # A suspended institution's keys stop answering.
    key = pool.key(first)
    pool.http.post(f"/v1/manage/institutions/{first['institution']['id']}/suspend", headers=ADMIN)
    assert pool.ask(key).status_code == 403


def test_applying_and_approving_an_institution(pool):
    r = pool.http.post("/v1/pool/institutions", json={"name": "New University", "contact": "it@example.org",
                                                      "daily_tokens": 10 ** 9, "allow_api": True, "kind": "school"})
    assert r.status_code == 201 and r.json()["status"] == "pending"
    listed = pool.http.get("/v1/manage/institutions", headers=ADMIN).json()["institutions"]
    assert listed[0]["daily_tokens"] == 2_000_000 and listed[0]["allow_api"] is False and not listed[0]["has_manager"]
    approved = pool.http.post(f"/v1/manage/institutions/{r.json()['id']}/approve", headers=ADMIN).json()
    assert approved["institution"]["status"] == "approved" and approved["manager_token"].startswith("uapm_")


def test_many_keys_at_once_and_a_key_typed_carelessly(pool):
    university = pool.institution()
    r = pool.http.post(f"/v1/manage/institutions/{university['institution']['id']}/keys",
                       headers=auth(university["manager_token"]), json={"label": "Class", "count": 30, "daily_tokens": 5000})
    keys = r.json()["keys"]
    assert len({k["key"] for k in keys}) == 30 and keys[29]["label"] == "Class 30"
    typed = keys[0]["key"].lower().replace("-", " ")
    assert normal_key(typed) == keys[0]["key"]
    assert pool.http.get("/v1/pool/key", headers=auth(typed)).json()["left_today"] == 5000


def test_a_report_names_the_answer_not_the_text(pool):
    donor_id, token = pool.donor()
    pool.computer(token)
    ready(pool)
    key = pool.key()
    answer = pool.ask(key).json()["id"]
    assert pool.http.post("/v1/pool/reports", headers=auth(pool.key()), json={"answer": answer}).status_code == 404
    assert pool.http.post("/v1/pool/reports", headers=auth(key), json={"answer": answer, "note": "insulting"}).status_code == 201
    reports = pool.http.get("/v1/manage/reports", headers=ADMIN).json()["reports"]
    assert reports[0]["donor_id"] == donor_id and reports[0]["note"] == "insulting"
    pool.http.post(f"/v1/manage/reports/{reports[0]['id']}/close", headers=ADMIN)
    assert pool.http.get("/v1/manage/reports", headers=ADMIN).json()["reports"] == []


def test_a_donor_who_leaves_is_gone(pool):
    _, token = pool.donor()
    pool.computer(token)
    ready(pool)
    assert pool.ask(pool.key()).status_code == 200
    assert pool.http.delete("/v1/pool/donor", headers=auth(token)).status_code == 200
    assert pool.http.get("/v1/pool/donor", headers=auth(token)).status_code == 401
    s = pool.status()
    assert s["capacity"]["computers"] == 0 and s["given"]["ever"]["answers"] == 1


def test_what_is_refused(pool):
    _, token = pool.donor()
    pool.computer(token)
    ready(pool)
    key = pool.key()
    ask = lambda **body: pool.http.post("/v1/chat/completions", headers=auth(key), json=body)
    hello = [{"role": "user", "content": "Hello"}]
    for body in ({}, {"messages": []}, {"messages": "x"}, {"messages": [{"role": "tool", "content": "x"}]},
                 {"messages": [{"role": "user", "content": [{"type": "image_url", "image_url": {"url": "x"}}]}]},
                 {"messages": hello, "tools": [{}]}, {"messages": hello, "temperature": 9}, {"messages": hello, "max_tokens": 0},
                 {"messages": hello + [{"role": "assistant", "content": "Hi"}]},
                 {"messages": [{"role": "user", "content": "x" * 40000}]}, {"messages": hello * 61}):
        r = ask(**body)
        assert r.status_code == 400 and r.json()["error"]["message"], body
    assert ask(messages=hello, model="gpt-9").status_code == 503
    assert pool.http.post("/v1/chat/completions", json={"messages": hello}).status_code == 401
    assert pool.http.post("/v1/pool/donors", json={"name": "x", "invite": "UAP-INVITE-WRONG"}).status_code == 403
    assert pool.http.post("/v1/pool/donors", json={"name": "x", "latitude": 1000, "longitude": 0}).status_code == 400
    assert pool.http.post("/v1/pool/donors", json={}).status_code == 400
    assert pool.http.post("/v1/pool/donors", content=b"[1]").status_code == 400
    # What the asker may set is held to the pool's limits.
    assert ask(messages=hello, max_tokens=10 ** 6).status_code == 200
    assert pool.computers[0].seen[-1]["max_tokens"] == 2048


def test_joining_too_often(tmp_path):
    p = Pool(tmp_path, joins_per_hour=2)
    try:
        codes = [p.http.post("/v1/pool/donors", json={"name": f"n{n}"}).status_code for n in range(3)]
        assert codes == [201, 201, 429]
    finally:
        p.close()


def test_a_closed_pool(tmp_path):
    p = Pool(tmp_path, open_applications=False)
    try:
        assert p.http.post("/v1/pool/donors", json={"name": "x"}).status_code == 403
        assert p.http.post("/v1/pool/institutions", json={"name": "x", "contact": "y"}).status_code == 403
        assert p.donor()[1].startswith("uapd_")
    finally:
        p.close()


def test_personal_details_are_taken_out():
    said = redacted("Write to kofi.mensah@example.edu.gh or call +233 24 123 4567. 12345678 + 87654321 = ?  x = +12.5")
    assert said == "Write to [e-mail address] or call [telephone number]. 12345678 + 87654321 = ?  x = +12.5"


def test_the_pages_are_there(pool):
    for path in ("/", "/chat", "/manage"):
        r = pool.http.get(path)
        assert r.status_code == 200 and "default-src 'self'" in r.headers["content-security-policy"]
        # Everything a page asks for is served here.
        for file in re.findall(r'(?:src|href)="(/static/[^"]+)"', r.text):
            assert pool.http.get(file).status_code == 200, file
        assert not re.search(r"<script(?![^>]*src=)|<style|\sstyle=|\son\w+=", r.text), "inline code: the policy blocks it"
    assert pool.http.get("/healthz").text == "ok"
