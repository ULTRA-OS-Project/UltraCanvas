# Server/ChatCubeRelay/tests/test_deploy_scripts.py
# deploy/update.sh, deploy/to-postgres.sh and deploy/moderate.sh: the folders
# they use are the ones their headers and README.md name, nothing is updated
# without a copy of the database, and a relay that is really running is
# updated, moved to PostgreSQL and put back - with a stand-in for systemd
# alone (the ones on a server: conftest.py).
# Version: 0.2.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

import pytest

import chatcube_relay
from chatcube_relay.database import open_database
from chatcube_relay.migrations import LATEST, _tables, current_version
from chatcube_relay.store import Store

RELAY = Path(__file__).resolve().parent.parent
UPDATE = RELAY / "deploy" / "update.sh"
MODERATE = RELAY / "deploy" / "moderate.sh"
TO_POSTGRES = RELAY / "deploy" / "to-postgres.sh"
FOLDERS = ("CHATCUBE_RELAY_HOME", "CHATCUBE_RELAY_ENV_FILE", "CHATCUBE_RELAY_BACKUPS")


def defaults() -> dict[str, str]:
    found = re.findall(r'^(CHATCUBE_\w+)="\$\(setting \w+ (/\S+)\)"$', UPDATE.read_text(encoding="utf-8"), re.M)
    assert {name for name, _ in found} == set(FOLDERS)
    return dict(found)


def test_the_header_of_the_update_script_names_the_folders_it_uses():
    text = UPDATE.read_text(encoding="utf-8")
    for name, folder in defaults().items():
        assert re.search(rf"^#   {name} +{re.escape(folder)}( |$)", text, re.M), name


def test_the_readme_names_the_folders_the_update_script_uses():
    text = (RELAY / "README.md").read_text(encoding="utf-8")
    for name, folder in defaults().items():
        row = next(line for line in text.splitlines() if line.startswith("|") and f"`{name}`" in line and "/" in line)
        assert row.split("|")[3].strip() == f"`{folder}`", name
    assert f"sudo {defaults()['CHATCUBE_RELAY_HOME']}/deploy/moderate.sh reports" in text


def test_the_other_scripts_look_where_the_relay_is_updated():
    for script, names in ((MODERATE, FOLDERS[:2]), (TO_POSTGRES, FOLDERS)):
        text = script.read_text(encoding="utf-8")
        for name in names:
            assert f"${{{name}:-{defaults()[name]}}}" in text, name


@pytest.mark.parametrize("settings", ["missing", "naming a database that is not there"])
def test_nothing_is_updated_without_the_database(tmp_path, settings):
    home, calls = tmp_path / "relay", tmp_path / "systemctl.calls"
    pip = home / ".venv" / "bin" / "pip"
    pip.parent.mkdir(parents=True)
    systemctl = tmp_path / "systemctl"
    for program in (pip, systemctl):
        program.write_text(f'#!/bin/sh\necho "$0 $*" >> "{calls}"\n', encoding="utf-8")
        program.chmod(0o755)
    (home / "kept.txt").write_text("the code that runs", encoding="utf-8")
    env_file, database = tmp_path / "relay.env", tmp_path / "data" / "relay.sqlite3"
    # Port 9 answers nobody. (Without the settings the script asks the relay's
    # usual port for its version, and no more.)
    if settings != "missing":
        env_file.write_text(f"CHATCUBE_RELAY_DB={database}\nCHATCUBE_RELAY_PORT=9\n", encoding="utf-8")

    ran = subprocess.run(["bash", str(UPDATE), str(RELAY)], capture_output=True, text=True, timeout=60, env={
        **os.environ, "CHATCUBE_RELAY_HOME": str(home), "CHATCUBE_RELAY_ENV_FILE": str(env_file),
        "CHATCUBE_RELAY_BACKUPS": str(tmp_path / "backups"), "CHATCUBE_SYSTEMCTL": str(systemctl),
        "CHATCUBE_RUN_AS": "env", "CHATCUBE_FORCE": "1"})

    assert ran.returncode == 1
    assert "no database at" in ran.stderr and str(env_file) in ran.stderr
    if settings != "missing":
        assert str(database) in ran.stderr
    assert "backed up" not in ran.stdout
    assert not calls.exists() and not (tmp_path / "backups").exists()       # nothing stopped, installed or copied
    assert (home / "kept.txt").read_text(encoding="utf-8") == "the code that runs"


def test_the_package_and_the_relay_say_the_same_version():
    """update.sh reads the package's version and asks the running relay for
    its own: two that differ are an update that is rolled back."""
    package = re.search(r'^version *= *"([^"]*)"', (RELAY / "pyproject.toml").read_text(encoding="utf-8"), re.M)
    assert package and package.group(1) == chatcube_relay.__version__


# ---- a relay that runs ---------------------------------------------------------------------

# systemd, as far as the scripts use it: it starts the relay with the settings
# in the file, says whether it runs, and stops it.
SYSTEMCTL = """#!{python}
import os, signal, subprocess, sys, time
home, env_file, pid_file = {home!r}, {env_file!r}, {pid_file!r}
def pid():
    try:
        number = int(open(pid_file).read())
        return number if open(f"/proc/{{number}}/stat").read().rsplit(")", 1)[1].split()[0] != "Z" else 0
    except (OSError, ValueError):
        return 0
if sys.argv[1] == "start":
    settings = [line.strip().split("=", 1) for line in open(env_file) if "=" in line and line[0] != "#"]
    child = subprocess.Popen([home + "/.venv/bin/python", "-m", "chatcube_relay"], cwd=home,
                             env={{**os.environ, **dict(settings)}}, start_new_session=True,
                             stdin=subprocess.DEVNULL, stdout=open(pid_file + ".log", "a"), stderr=subprocess.STDOUT)
    open(pid_file, "w").write(str(child.pid))
elif sys.argv[1] == "stop":
    if pid():
        os.kill(pid(), signal.SIGTERM)
    while pid():
        time.sleep(0.05)
elif sys.argv[1] == "is-active":
    sys.exit(0 if pid() else 3)
"""


class Running:
    """A relay installed in a folder and running, and the scripts used on it."""

    def __init__(self, folder: Path, database: str) -> None:
        self.folder, self.home, self.env_file = folder, folder / "relay", folder / "relay.env"
        self.backups, self.systemctl = folder / "backups", folder / "systemctl"
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        self.copy_to(self.home)
        programs = {
            self.home / ".venv/bin/python": f'#!/bin/sh\nexec {sys.executable} "$@"\n',
            self.home / ".venv/bin/pip": "#!/bin/sh\n",
            self.systemctl: SYSTEMCTL.format(python=sys.executable, home=str(self.home),
                                             env_file=str(self.env_file), pid_file=str(folder / "pid"))}
        for path, text in programs.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
            path.chmod(0o755)
        self.env_file.write_text(f"# the settings\nCHATCUBE_RELAY_DB={database}\nCHATCUBE_RELAY_PORT={self.port}\n",
                                 encoding="utf-8")
        self.env_file.chmod(0o640)
        self.service("start")
        self.health(within=20)

    @staticmethod
    def copy_to(folder: Path) -> Path:
        shutil.copytree(RELAY / "chatcube_relay", folder / "chatcube_relay",
                        ignore=shutil.ignore_patterns("__pycache__"))
        shutil.copy(RELAY / "pyproject.toml", folder)
        return folder

    def service(self, what: str) -> None:
        subprocess.run([str(self.systemctl), what, "chatcube-relay"], check=True, timeout=20)

    def health(self, within: float = 5) -> dict:
        until = time.monotonic() + within
        while True:
            try:
                with urllib.request.urlopen(f"http://127.0.0.1:{self.port}/healthz", timeout=2) as answer:
                    return json.load(answer)
            except OSError:
                if time.monotonic() > until:
                    raise AssertionError((self.folder / "pid.log").read_text()) from None
                time.sleep(0.1)

    def run(self, script: Path, *args: str, **settings: str) -> subprocess.CompletedProcess:
        return subprocess.run(["bash", str(script), *args], capture_output=True, text=True, timeout=60, env={
            **os.environ, "CHATCUBE_RELAY_HOME": str(self.home), "CHATCUBE_RELAY_ENV_FILE": str(self.env_file),
            "CHATCUBE_RELAY_BACKUPS": str(self.backups), "CHATCUBE_SYSTEMCTL": str(self.systemctl),
            "CHATCUBE_RUN_AS": "env", **settings})


@pytest.fixture
def running(tmp_path):
    relays = []

    def start(database: str) -> Running:
        relays.append(Running(tmp_path, database))
        return relays[-1]
    yield start
    for relay in relays:
        relay.service("stop")


def newer(folder: Path, answers: str) -> Path:
    """A version 9.0.0 whose schema has one step more, and which says it is `answers`."""
    Running.copy_to(folder)
    package, module, steps = folder / "pyproject.toml", *(folder / "chatcube_relay" / n
                                                          for n in ("__init__.py", "migrations.py"))
    package.write_text(package.read_text().replace(f'"{chatcube_relay.__version__}"', '"9.0.0"', 1))
    module.write_text(module.read_text().replace(chatcube_relay.__version__, answers))
    steps.write_text(steps.read_text().replace(
        "LATEST = MIGRATIONS[-1].version",
        "MIGRATIONS.append(Migration(LATEST_HERE, 'one more', lambda db: db.execute("
        "'CREATE TABLE one_more (x INTEGER)')))\nLATEST = MIGRATIONS[-1].version".replace(
            "LATEST_HERE", str(LATEST + 1))))
    return folder


def an_id(database: str) -> None:
    store = Store(database)
    store.add_user("a" * 32, bytes(32), "Zoë")
    store.close()


def is_as_it_was(database: str) -> bool:
    db = open_database(database)
    names = [r["display_name"] for r in db.execute("SELECT display_name FROM users")]
    found = (current_version(db), "one_more" in _tables(db), names)
    db.close()
    return found == (LATEST, False, ["Zoë"])


@pytest.mark.file_too
@pytest.mark.parametrize("where", ["file", "server"])
def test_a_running_relay_is_updated_or_put_back_with_its_data(tmp_path, running, request, where):
    database = str(tmp_path / "relay.sqlite3") if where == "file" else request.getfixturevalue("server").url("live")
    an_id(database)
    relay = running(database)

    broken = relay.run(UPDATE, str(newer(tmp_path / "broken", "8.9.9")))
    assert broken.returncode == 1 and "rolling back" in broken.stdout, broken.stdout + broken.stderr
    assert "could not be put back" not in broken.stdout + broken.stderr
    assert relay.health()["version"] == chatcube_relay.__version__
    assert is_as_it_was(database)

    good = relay.run(UPDATE, str(newer(tmp_path / "good", "9.0.0")))
    assert good.returncode == 0, good.stdout + good.stderr
    assert relay.health()["version"] == "9.0.0"
    kept = {path.name for path in relay.backups.glob("*/*")}
    assert kept == {"code.tar.gz", "relay.sqlite3" if where == "file" else "relay.dump"}
    relay.service("stop")


def test_nothing_is_updated_when_the_server_does_not_open_the_database(tmp_path, running, server):
    relay = running(server.url("live"))
    relay.env_file.write_text(f"CHATCUBE_RELAY_DB=postgresql://nobody@127.0.0.1:9/none\nCHATCUBE_RELAY_PORT={relay.port}\n")
    ran = relay.run(UPDATE, str(newer(tmp_path / "good", "9.0.0")))
    assert ran.returncode == 1 and "does not open the relay's database" in ran.stderr
    assert not relay.backups.exists() and relay.health()["version"] == chatcube_relay.__version__


@pytest.mark.file_too
def test_a_running_relay_goes_to_postgresql_once(tmp_path, running, server):
    path, url = str(tmp_path / "relay.sqlite3"), server.url("moved")
    an_id(path)
    relay = running(path)
    before = relay.env_file.read_text()
    assert relay.health()["database"] == "sqlite"

    ran = relay.run(TO_POSTGRES, CHATCUBE_RELAY_POSTGRES=url)
    assert ran.returncode == 0, ran.stdout + ran.stderr
    assert relay.health()["database"] == "postgresql" and is_as_it_was(url) and is_as_it_was(path)
    settings = relay.env_file.read_text()
    assert f"#CHATCUBE_RELAY_DB={path}\n" in settings and f"\nCHATCUBE_RELAY_DB={url}\n" in settings
    assert f"CHATCUBE_RELAY_PORT={relay.port}\n" in settings and relay.env_file.stat().st_mode & 0o777 == 0o640
    assert [p.read_text() for p in relay.backups.glob("*-before-postgres/settings")] == [before]

    again = relay.run(TO_POSTGRES, CHATCUBE_RELAY_POSTGRES=url)
    assert again.returncode == 0 and "nothing to do" in again.stdout


@pytest.mark.file_too
@pytest.mark.parametrize("fails", ["the database is in use", "the relay does not start on it"])
def test_a_move_that_fails_leaves_the_relay_on_its_file(tmp_path, running, server, fails):
    path, url = str(tmp_path / "relay.sqlite3"), server.url("moved")
    an_id(path)
    relay = running(path)
    before = relay.env_file.read_text()
    if fails == "the database is in use":
        Store(url).add_user("b" * 32, bytes(32), "Somebody else")
    else:
        main = relay.home / "chatcube_relay" / "__main__.py"
        main.write_text("import os, sys\nif 'postgres' in os.environ['CHATCUBE_RELAY_DB']: sys.exit('no')\n"
                        + main.read_text().replace("from __future__ import annotations\n", ""))

    ran = relay.run(TO_POSTGRES, CHATCUBE_RELAY_POSTGRES=url)
    assert ran.returncode == 1 and "going back to the file" in ran.stderr, ran.stdout + ran.stderr
    assert relay.env_file.read_text() == before
    assert relay.health()["database"] == "sqlite" and is_as_it_was(path)


def test_only_a_relay_that_can_is_moved(tmp_path):
    home, env_file = tmp_path / "relay", tmp_path / "relay.env"
    python = home / ".venv" / "bin" / "python"
    python.parent.mkdir(parents=True)
    python.write_text("#!/bin/sh\n")
    python.chmod(0o755)
    env_file.write_text("CHATCUBE_RELAY_PORT=9\n")
    ran = subprocess.run(["bash", str(TO_POSTGRES)], capture_output=True, text=True, timeout=20, env={
        **os.environ, "CHATCUBE_RELAY_HOME": str(home), "CHATCUBE_RELAY_ENV_FILE": str(env_file)})
    assert ran.returncode == 1 and "needs 1.21.0 or later: run update.sh first" in ran.stderr
