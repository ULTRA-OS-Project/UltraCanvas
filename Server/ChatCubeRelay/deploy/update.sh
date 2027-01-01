#!/bin/bash
# Server/ChatCubeRelay/deploy/update.sh
# Updates a running ChatCube relay to the code in SOURCE_DIR, safely: the
# database backed up first (an upgrade migrates it, and the older relay then
# refuses it), the code installed, the relay restarted and asked for its
# version - and, when it does not come back with the version it was given,
# the previous code and database put back and started again.
#
#   sudo deploy/update.sh [SOURCE_DIR]        # SOURCE_DIR: a copy of Server/ChatCubeRelay
#
# For the layout of the live server: everything under the home folder of the
# user chatcube-relay, who runs it - the code in ChatCubeRelay with its
# virtual environment in .venv, the settings in conf/.env (the database's path
# in CHATCUBE_RELAY_DB, or the postgresql:// address of its database;
# data/relay.sqlite3 when it names none; the address it
# listens on in CHATCUBE_RELAY_HOST / _PORT), the backups in backups. Another
# layout sets these variables, the first three together:
#
#   CHATCUBE_RELAY_HOME      /home/chatcube-relay/ChatCubeRelay  the installed code
#   CHATCUBE_RELAY_ENV_FILE  /home/chatcube-relay/conf/.env      the settings it runs with
#   CHATCUBE_RELAY_BACKUPS   /home/chatcube-relay/backups        (the last CHATCUBE_KEEP_BACKUPS kept)
#   CHATCUBE_RELAY_USER      chatcube-relay                who runs it (and owns the code)
#   CHATCUBE_RELAY_SERVICE   chatcube-relay                the systemd unit
#   CHATCUBE_KEEP_BACKUPS    5
#   CHATCUBE_SYSTEMCTL       systemctl                     (tests put a stand-in here)
#   CHATCUBE_RUN_AS          "sudo -u $CHATCUBE_RELAY_USER"  how a command runs as that user
#   CHATCUBE_FORCE           0                             1: install even the version running
#
# Before 0.2.0 these had no CHATCUBE_ prefix (RELAY_HOME, KEEP_BACKUPS, ...);
# an old name is still read when the new one is unset, with a warning.
# Through sudo, which clears the environment, set them on its command line:
# sudo CHATCUBE_RELAY_HOME=... CHATCUBE_RELAY_ENV_FILE=... deploy/update.sh ...
# (README.md, "Updating a running relay", has the line for the layout of
# deploy/chatcube-relay.service: /opt, /etc and /var/lib.)
#
# The CI deploy job (.github/workflows/chatcube-relay.yml) only copies the
# new code to the server, to ~/chatcube-relay-src of its deploy user; the
# operator logs in and runs this with that folder as SOURCE_DIR. Exit 0: the
# relay runs the new version. Exit 1: it was rolled back (or nothing was
# changed) and runs what it ran before.
#
# Version: 0.3.0 - a relay on PostgreSQL (to-postgres.sh): backed up with pg_dump, put back whole
# Version: 0.2.1 - changes nothing when the database is not where the settings say: it installed the new version
#                 without a copy of it, and said it had one; the folders above are the ones it uses
# Version: 0.2.0 - its settings are named CHATCUBE_* (CHATCUBE_RELAY_HOME, ...);
#                 the 0.1 names (RELAY_HOME, ...) are still read, with a warning
# Version: 0.1.0
# Last Modified: 2026-12-31
# Author: UltraCanvas Framework / ULTRA OS
set -euo pipefail

SOURCE_DIR="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
# Each setting by its CHATCUBE_ name; the name it had before 0.2.0 (without
# the prefix) is still read when the new one is unset, with a warning, so a
# server set up for 0.1 keeps its layout until its operator renames it.
setting() {     # setting NAME DEFAULT: $CHATCUBE_NAME, else $NAME (warned), else DEFAULT
    local new="CHATCUBE_$1" old="$1"
    if [ -n "${!new:-}" ]; then
        printf '%s' "${!new}"
    elif [ -n "${!old:-}" ]; then
        echo "update.sh: $old is read as $new - rename it (the unprefixed name goes in a later version)" >&2
        printf '%s' "${!old}"
    else
        printf '%s' "$2"
    fi
}
CHATCUBE_RELAY_HOME="$(setting RELAY_HOME /home/chatcube-relay/ChatCubeRelay)"
CHATCUBE_RELAY_USER="$(setting RELAY_USER chatcube-relay)"
CHATCUBE_RELAY_SERVICE="$(setting RELAY_SERVICE chatcube-relay)"
CHATCUBE_RELAY_ENV_FILE="$(setting RELAY_ENV_FILE /home/chatcube-relay/conf/.env)"
CHATCUBE_RELAY_BACKUPS="$(setting RELAY_BACKUPS /home/chatcube-relay/backups)"
CHATCUBE_KEEP_BACKUPS="$(setting KEEP_BACKUPS 5)"
CHATCUBE_SYSTEMCTL="$(setting SYSTEMCTL systemctl)"
CHATCUBE_RUN_AS="$(setting RUN_AS "sudo -u $CHATCUBE_RELAY_USER")"
CHATCUBE_FORCE="$(setting FORCE 0)"
export PIP_DISABLE_PIP_VERSION_CHECK=1

say() { echo "update.sh: $*"; }
die() { echo "update.sh: $*" >&2; exit 1; }

# ---- what is being installed, and where it runs ------------------------------
[ -f "$SOURCE_DIR/pyproject.toml" ] && [ -d "$SOURCE_DIR/chatcube_relay" ] ||
    die "$SOURCE_DIR is not a copy of Server/ChatCubeRelay (no pyproject.toml / chatcube_relay)"
[ -x "$CHATCUBE_RELAY_HOME/.venv/bin/pip" ] || die "$CHATCUBE_RELAY_HOME/.venv is missing - install the relay first (README: Running it)"
new_version=$(sed -n 's/^version *= *"\([^"]*\)".*/\1/p' "$SOURCE_DIR/pyproject.toml" | head -1)
[ -n "$new_version" ] || die "no version in $SOURCE_DIR/pyproject.toml"

# The settings the unit reads: the database and the address to ask.
env_value() {
    [ -f "$CHATCUBE_RELAY_ENV_FILE" ] || return 0
    sed -n "s/^$1=//p" "$CHATCUBE_RELAY_ENV_FILE" | tail -1 | sed 's/^"\(.*\)"$/\1/'
}
db="$(env_value CHATCUBE_RELAY_DB)"; db="${db:-/home/chatcube-relay/data/relay.sqlite3}"
host="$(env_value CHATCUBE_RELAY_HOST)"; host="${host:-127.0.0.1}"
port="$(env_value CHATCUBE_RELAY_PORT)"; port="${port:-8790}"
[ "$host" = "0.0.0.0" ] && host=127.0.0.1
health="http://$host:$port/healthz"

running_version() {
    curl -fsS --max-time 3 "$health" 2>/dev/null | sed -n 's/.*"version" *: *"\([^"]*\)".*/\1/p'
}
# The version the relay answers with ("" if none). It answers in a second or
# two, but later when it first brings a database of millions of rows along: as
# long as it runs it is waited for, up to half an hour - and one that does not
# run is given up after 10 s of that.
wait_for_version() {
    local v="" i down=0
    for i in $(seq 1 3600); do
        v=$(running_version || true)
        [ -n "$v" ] && break
        "$CHATCUBE_SYSTEMCTL" is-active --quiet "$CHATCUBE_RELAY_SERVICE" || down=$((down + 1))
        [ "$down" -lt 20 ] || break
        [ $((i % 120)) != 60 ] || say "the relay is still starting" >&2
        sleep 0.5
    done
    echo "$v"
}

old_version=$(running_version || true)
say "relay at $health: ${old_version:-not answering}; installing $new_version from $SOURCE_DIR"
if [ "$old_version" = "$new_version" ] && [ "$CHATCUBE_FORCE" != 1 ]; then
    say "already $new_version - nothing to do (CHATCUBE_FORCE=1 installs it again)"
    exit 0
fi

# Without the database there is nothing to go back to: the new version
# changes it, and the old one then refuses it.
case "$db" in
    postgresql://*|postgres://*)
        on_server=1
        command -v pg_dump >/dev/null && command -v psql >/dev/null ||
            die "pg_dump and psql are missing (the package postgresql-client) - nothing was changed"
        schema=$(cd / && $CHATCUBE_RUN_AS psql -qAtc "SELECT current_schema()" "$db") && [ -n "$schema" ] ||
            die "PostgreSQL does not open the relay's database - nothing was changed. Its address is read from\
 CHATCUBE_RELAY_DB in $CHATCUBE_RELAY_ENV_FILE" ;;
    *)
        on_server=0
        [ -f "$db" ] || die "no database at $db - nothing was changed. The relay's settings are read from\
 $CHATCUBE_RELAY_ENV_FILE; when they are in another file, name it with CHATCUBE_RELAY_ENV_FILE" ;;
esac

# ---- back up, install, restart ----------------------------------------------------
stamp=$(date -u +%Y%m%d-%H%M%S)
backup="$CHATCUBE_RELAY_BACKUPS/$stamp-from-${old_version:-unknown}"
mkdir -p "$backup"
"$CHATCUBE_SYSTEMCTL" stop "$CHATCUBE_RELAY_SERVICE"
if [ "$on_server" = 1 ]; then
    # (Only its owner reads it: it holds what the relay knows.)
    (umask 077; cd / && $CHATCUBE_RUN_AS pg_dump -Fc -Z1 -n "$schema" "$db" > "$backup/relay.dump") || {
        "$CHATCUBE_SYSTEMCTL" start "$CHATCUBE_RELAY_SERVICE"
        die "the database could not be backed up - nothing was changed, and the relay was started again"
    }
else
    # Stopped, the database is whole on disk; its -wal / -shm, when there are
    # any, go with it.
    for f in "$db" "$db-wal" "$db-shm"; do
        [ -f "$f" ] && cp -p "$f" "$backup/"
    done
fi
# The code as it was, for a roll-back (not the virtual environment: pip
# puts the old package back into it).
tar -C "$CHATCUBE_RELAY_HOME" --exclude=.venv -czf "$backup/code.tar.gz" .
say "backed up the database and the code to $backup"

# The database as it was backed up, in one transaction: what the new version
# made there goes, and what was there comes back - or nothing changes.
restore_server() {
    {
        cat <<'SQL'
DO $$ DECLARE t text; BEGIN
    FOR t IN SELECT format('%I.%I', schemaname, tablename) FROM pg_tables WHERE schemaname = current_schema() LOOP
        EXECUTE 'DROP TABLE IF EXISTS ' || t || ' CASCADE';
    END LOOP;
END $$;
SQL
        pg_restore --no-owner -n "$schema" -f - "$backup/relay.dump"
    } | (cd / && $CHATCUBE_RUN_AS psql -qX -o /dev/null -v ON_ERROR_STOP=1 --single-transaction "$db")
}

rollback() {
    say "rolling back to ${old_version:-the previous code}"
    "$CHATCUBE_SYSTEMCTL" stop "$CHATCUBE_RELAY_SERVICE" || true
    find "$CHATCUBE_RELAY_HOME" -mindepth 1 -maxdepth 1 ! -name .venv ! -name .env -exec rm -rf {} +
    tar -C "$CHATCUBE_RELAY_HOME" -xzf "$backup/code.tar.gz"
    if [ "$on_server" = 1 ]; then
        restore_server || say "the database could not be put back - its backup is $backup/relay.dump"
    else
        for f in "$db" "$db-wal" "$db-shm"; do
            rm -f "$f"
            [ -f "$backup/$(basename "$f")" ] && cp -p "$backup/$(basename "$f")" "$f"
        done
    fi
    $CHATCUBE_RUN_AS "$CHATCUBE_RELAY_HOME/.venv/bin/pip" install -q -e "$CHATCUBE_RELAY_HOME" || true
    "$CHATCUBE_SYSTEMCTL" start "$CHATCUBE_RELAY_SERVICE"
    local back
    back=$(wait_for_version)
    say "after the roll-back the relay answers: ${back:-nothing}"
    exit 1
}

# The new code in place of the old (tar, which every server has); the
# virtual environment and a local .env stay.
find "$CHATCUBE_RELAY_HOME" -mindepth 1 -maxdepth 1 ! -name .venv ! -name .env -exec rm -rf {} + || rollback
tar -C "$SOURCE_DIR" --exclude=./.venv --exclude=__pycache__ --exclude=./.env --exclude='*.sqlite3*' -cf - . |
    tar -C "$CHATCUBE_RELAY_HOME" -xf - || rollback
chown -R "$CHATCUBE_RELAY_USER": "$CHATCUBE_RELAY_HOME" 2>/dev/null || true
$CHATCUBE_RUN_AS "$CHATCUBE_RELAY_HOME/.venv/bin/pip" install -q -e "$CHATCUBE_RELAY_HOME" || rollback
"$CHATCUBE_SYSTEMCTL" start "$CHATCUBE_RELAY_SERVICE" || rollback

now=$(wait_for_version)
if [ "$now" != "$new_version" ]; then
    say "the relay answered '${now:-nothing}', not $new_version"
    rollback
fi
say "the relay runs $new_version (was ${old_version:-unknown})"

# The last CHATCUBE_KEEP_BACKUPS backups kept.
ls -1d "$CHATCUBE_RELAY_BACKUPS"/*/ 2>/dev/null | sort | head -n -"$CHATCUBE_KEEP_BACKUPS" | xargs -r rm -rf
