# Server/ChatCubeRelay/tests/test_deploy_scripts.py
# deploy/update.sh and deploy/moderate.sh: the folders they use are the ones
# their headers and README.md name, and nothing is updated without a copy of
# the database.
# Version: 0.1.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
import os
import re
import subprocess
from pathlib import Path

import pytest

RELAY = Path(__file__).resolve().parent.parent
UPDATE = RELAY / "deploy" / "update.sh"
MODERATE = RELAY / "deploy" / "moderate.sh"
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


def test_the_reports_are_looked_for_where_the_relay_is_updated():
    text = MODERATE.read_text(encoding="utf-8")
    for name in ("CHATCUBE_RELAY_HOME", "CHATCUBE_RELAY_ENV_FILE"):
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
    import chatcube_relay
    package = re.search(r'^version *= *"([^"]*)"', (RELAY / "pyproject.toml").read_text(encoding="utf-8"), re.M)
    assert package and package.group(1) == chatcube_relay.__version__
